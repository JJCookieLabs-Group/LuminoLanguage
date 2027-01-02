#pragma once
#include "lce_legacy.hpp"
// Pure integer functions use a checked, allocation-free local stack.
namespace lce {
enum class Op:uint8_t {Constant,Local,Add,Sub,Mul,Less,LessEq,Greater,GreaterEq,Eq,Ne,Branch,Jump,Self,Return,LocalAdd,LocalSub,LocalMul,LocalLess,LocalLessEq,LocalGreater,LocalGreaterEq,LocalEq,LocalNe,LocalLessBranch,LocalLessEqBranch,LocalGreaterBranch,LocalGreaterEqBranch,LocalEqBranch,LocalNeBranch};
struct Ins {Op op; int64_t operand=0; uint8_t local=0; uint16_t target=0;};
struct Code {shared_ptr<const lce_legacy::Code> legacy;vector<Ins> ins;vector<int64_t> defaults;size_t required=0,arity=0;bool recursive=false;};
#if defined(LUMINO_COMPACT_BUILD) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("Os")
#endif
struct Compiler {
    bool direct_allowed=false;
    string name;vector<string> params;Code code;
    void emit(Op op,int64_t n=0){code.ins.push_back({op,n});}
    bool literal(N n,int64_t& v){if(!n)return false;cpp_int x;
        if(n->k()=="num"&&n->t.find_first_not_of("0123456789")==string::npos&&!n->t.empty())x=parseint(n->t);
        else if(n->k()=="un"&&n->a().size()==1&&(n->t=="-"||n->t=="+")){int64_t a;if(!literal(n->a()[0],a)||a==INT64_MIN)return false;x=n->t=="-"?-a:a;}
        else return false;if(x<INT64_MIN||x>INT64_MAX)return false;v=x.convert_to<int64_t>();return true;}
    bool expr(N n,bool condition=false){if(!n)return false;int64_t v;
        if(literal(n,v)){emit(Op::Constant,v);return true;}
        if(n->k()=="name"){auto it=find(params.begin(),params.end(),n->t);if(it==params.end())return false;emit(Op::Local,it-params.begin());return true;}
        if(n->k()=="bin"&&n->a().size()==2){Op op;
            if(n->t=="+")op=Op::Add;else if(n->t=="-")op=Op::Sub;else if(n->t=="*")op=Op::Mul;
            else if(condition&&n->t=="<")op=Op::Less;else if(condition&&n->t=="<=")op=Op::LessEq;else if(condition&&n->t==">")op=Op::Greater;else if(condition&&n->t==">=")op=Op::GreaterEq;else if(condition&&n->t=="==")op=Op::Eq;else if(condition&&n->t=="!=")op=Op::Ne;else return false;
            // Fuse a local operand and an immediate without changing evaluation order.
            // Every fused operation has the same overflow fallback as the original.
            if(n->a()[0]->k()=="name"){
                auto it=find(params.begin(),params.end(),n->a()[0]->t);int64_t imm;
                if(it!=params.end()&&literal(n->a()[1],imm)){
                    auto fused=static_cast<Op>(static_cast<unsigned>(Op::LocalAdd)+static_cast<unsigned>(op)-static_cast<unsigned>(Op::Add));
                    code.ins.push_back({fused,imm,static_cast<uint8_t>(it-params.begin())});return true;
                }
            }
            if(!expr(n->a()[0])||!expr(n->a()[1]))return false;emit(op);return true;}
        if(n->k()=="call"&&!n->a().empty()&&n->a()[0]->k()=="name"){
            vector<N> args;
            if(n->a()[0]->t==name&&direct_allowed){args.assign(n->a().begin()+1,n->a().end());}
            else if(n->a()[0]->t=="function"&&n->a().size()==3){
                auto target=n->a()[1];if(target->k()!="format"||target->a().size()!=1||target->a()[0]->k()!="str"||target->a()[0]->t!=name)return false;
                auto packed=n->a()[2];if(packed->k()!="tuple"&&packed->k()!="argpack")return false;args=packed->a();
            }else return false;
            if(args.size()<code.required||args.size()>params.size())return false;
            for(auto& a:args)if(!expr(a))return false;
            for(size_t j=args.size();j<params.size();++j)emit(Op::Constant,code.defaults[j]);
            code.recursive=true;emit(Op::Self);return true;
        }return false;
    }
    bool block(N n){for(auto& st:n->a()){
        if(st->k()=="pass")continue;
        if(st->k()=="jump"&&st->t=="return"&&st->a().size()==1){if(!expr(st->a()[0]))return false;emit(Op::Return);continue;}
        if(st->k()!="if")return false;
        vector<size_t> ends;
        for(size_t j=0;j<st->a().size();j+=2){auto cond=st->a()[j];size_t branch=0;
            if(cond){if(!expr(cond,true))return false;branch=code.ins.size();emit(Op::Branch);}
            if(!block(st->a()[j+1]))return false;
            if(cond){ends.push_back(code.ins.size());emit(Op::Jump);code.ins[branch].operand=code.ins.size();}}
        for(auto j:ends)code.ins[j].operand=code.ins.size();
    }return true;}
    shared_ptr<const Code> compile(N n){
        const char* mode=std::getenv("LUMINO_HPE_CALLS");
        if(mode&&string(mode)=="legacy"){
            auto old=lce_legacy::Compiler().compile(n);if(!old)return nullptr;
            code.legacy=std::move(old);code.recursive=code.legacy->recursive;code.required=code.legacy->required;code.arity=code.legacy->arity;return make_shared<Code>(std::move(code));
        }
if(n->k()!="def"||n->names.empty()||n->names[0]!="int")return nullptr;name=n->t;direct_allowed=n->u.empty();bool optional=false;
        for(auto& p:n->a()[0]->a()){
            if(p->names!=vector<string>{"int"}||p->t==name||has(params,p->t)||params.size()>=16)return nullptr;
            params.push_back(p->t);int64_t v=0;
            if(p->a().empty()){if(optional)return nullptr;++code.required;}else{optional=true;if(!literal(p->a()[0],v))return nullptr;}
            code.defaults.push_back(v);
        }code.arity=params.size();if(!block(n->a()[1])||code.ins.empty()||code.ins.size()>512)return nullptr;
        // Combine a local/immediate test with its conditional branch. Keep branch slots for target stability.
        for(size_t j=0;j+1<code.ins.size();++j){auto& a=code.ins[j];auto& b=code.ins[j+1];
            if(a.op>=Op::LocalLess&&a.op<=Op::LocalNe&&b.op==Op::Branch){
                a.op=static_cast<Op>(static_cast<unsigned>(Op::LocalLessBranch)+static_cast<unsigned>(a.op)-static_cast<unsigned>(Op::LocalLess));a.target=static_cast<uint16_t>(b.operand);
            }
        }
        // For functions with no fused operation, retain the original compact instruction layout.
        // Both kernels have the same guarded integer semantics; do not dispatch by function name.
        if(!(mode&&string(mode)=="fused")&&std::none_of(code.ins.begin(),code.ins.end(),[](const Ins& i){return i.op>=Op::LocalAdd;})){
            auto old=make_shared<lce_legacy::Code>();old->arity=code.arity;old->required=code.required;old->recursive=code.recursive;old->defaults=code.defaults;
            old->ins.reserve(code.ins.size());for(const auto& i:code.ins)old->ins.push_back({static_cast<lce_legacy::Op>(i.op),i.operand});
            code.legacy=std::move(old);vector<Ins>().swap(code.ins);
        }
        return make_shared<Code>(std::move(code));}
};
#if defined(LUMINO_COMPACT_BUILD) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif

// Pure speculative execution can retry safely in the boxed VM on overflow.
inline bool execute(const Code& c,const A& args,int64_t& result){
    if(c.legacy)return lce_legacy::execute(*c.legacy,args,result);
#if defined(__GNUC__) || defined(__clang__)
    if(args.size()<c.required||args.size()>c.arity)return false;
    constexpr size_t value_limit=8192,frame_limit=256;
    int64_t values[value_limit];struct Frame{size_t pc,base;};Frame frames[frame_limit];
    size_t top=0,base=0,pc=0,depth=0;
    for(auto& a:args){if(a->type_id!=LVSId::SmallInt)return false;values[top++]=a->small_value();}
    for(;top<c.arity;++top)values[top]=c.defaults[top];
    while(pc<c.ins.size()){
        if(top>=value_limit)return false;
        const auto& i=c.ins[pc++];int64_t x,y,r;
        switch(i.op){
        case Op::Constant:values[top++]=i.operand;break;
        case Op::Local:values[top++]=values[base+i.operand];break;
        case Op::Branch:if(!values[--top])pc=i.operand;break;
        case Op::Jump:pc=i.operand;break;
        case Op::Self:if(depth>=frame_limit)return false;frames[depth++]={pc,base};base=top-c.arity;pc=0;break;
        case Op::Return:r=values[--top];if(!depth){result=r;return true;}top=base;values[top++]=r;--depth;pc=frames[depth].pc;base=frames[depth].base;break;
        case Op::LocalAdd:if(__builtin_add_overflow(values[base+i.local],i.operand,&r))return false;values[top++]=r;break;
        case Op::LocalSub:if(__builtin_sub_overflow(values[base+i.local],i.operand,&r))return false;values[top++]=r;break;
        case Op::LocalMul:if(__builtin_mul_overflow(values[base+i.local],i.operand,&r))return false;values[top++]=r;break;
        case Op::LocalLess:values[top++]=values[base+i.local]<i.operand;break;
        case Op::LocalLessBranch:pc=values[base+i.local]<i.operand?pc+1:i.target;break;
        case Op::LocalLessEq:values[top++]=values[base+i.local]<=i.operand;break;
        case Op::LocalLessEqBranch:pc=values[base+i.local]<=i.operand?pc+1:i.target;break;
        case Op::LocalGreater:values[top++]=values[base+i.local]>i.operand;break;
        case Op::LocalGreaterBranch:pc=values[base+i.local]>i.operand?pc+1:i.target;break;
        case Op::LocalGreaterEq:values[top++]=values[base+i.local]>=i.operand;break;
        case Op::LocalGreaterEqBranch:pc=values[base+i.local]>=i.operand?pc+1:i.target;break;
        case Op::LocalEq:values[top++]=values[base+i.local]==i.operand;break;
        case Op::LocalEqBranch:pc=values[base+i.local]==i.operand?pc+1:i.target;break;
        case Op::LocalNe:values[top++]=values[base+i.local]!=i.operand;break;
        case Op::LocalNeBranch:pc=values[base+i.local]!=i.operand?pc+1:i.target;break;
        default:y=values[--top];x=values[--top];
            switch(i.op){
            case Op::Add:if(__builtin_add_overflow(x,y,&r))return false;break;
            case Op::Sub:if(__builtin_sub_overflow(x,y,&r))return false;break;
            case Op::Mul:if(__builtin_mul_overflow(x,y,&r))return false;break;
            case Op::Less:r=x<y;break;case Op::LessEq:r=x<=y;break;case Op::Greater:r=x>y;break;case Op::GreaterEq:r=x>=y;break;case Op::Eq:r=x==y;break;case Op::Ne:r=x!=y;break;
            default:return false;}
            values[top++]=r;break;
        }
    }
#endif
    return false;
}
}

