// Experimental isolated integer/string/list path. It may decline and replay
// only functions proven to have no observable writes or external calls.
// All mutable lists are created here; only scalar inputs/results are accepted.
struct RawLocalValue {
    enum Kind:uint8_t {Unset,Int,Bool,Str,List,Void} kind=Unset;
    int64_t n=0;
    std::string_view s;
};
struct RawLocalInstruction {
    lvm_local::Ins in;
    lvm_local::Type type=lvm_local::Type::Any;
    RawLocalValue constant;
    const lvm_local::CharTable* table=nullptr;
    enum Member:uint8_t {None,Length,Append,Sort,Reverse} member=None;
    uint16_t arg=0;
    bool return_to_parent=false;
    uint16_t return_reg=0;
};
struct RawLocalPlan {
    vector<RawLocalInstruction> instructions;
    vector<lvm_local::Type> types;
    size_t list_count=0, calls=0;
};
static bool raw_local_coerce(RawLocalValue& dst,const RawLocalValue& src,lvm_local::Type t){
    using T=lvm_local::Type;using K=RawLocalValue;
    if(src.kind==K::Unset)return false;
    bool ok=t==T::Any||(t==T::Int&&src.kind==K::Int)||(t==T::Bool&&src.kind==K::Bool)||
        (t==T::String&&src.kind==K::Str)||(t==T::Char&&src.kind==K::Str&&!src.s.empty()&&std::all_of(src.s.begin()+1,src.s.end(),[](char c){return (static_cast<unsigned char>(c)&0xc0)==0x80;}))||
        ((t==T::IntList||t==T::List)&&src.kind==K::List)||(t==T::Void&&src.kind==K::Void);
    if(ok)dst=src;return ok;
}
// Build per invocation so rebinding a lexical function cannot reuse stale code.
bool raw_local_build(RawLocalPlan& out,const lvm_local::Code& code,const S& scope,
                     unsigned depth=0, const vector<uint16_t>* parent_args=nullptr,uint16_t parent_result=0){
    using O=lvm_local::Op;using T=lvm_local::Type;using K=lvm_local::Kind;using R=RawLocalValue;
    if(depth>1||out.types.size()+code.types.size()>384||out.instructions.size()+code.ins.size()>4096||
       !code.externals.empty()||(!code.scans.empty())||(!code.strides.empty())||
       (code.result!=T::Int&&code.result!=T::Bool))return false;
    if(!std::all_of(code.types.begin(),code.types.end(),[](T t){return t==T::Int||t==T::Bool||t==T::Any||t==T::String||t==T::Char||t==T::List||t==T::IntList;}))return false;
    for(size_t j=0;j<code.arity;++j)if(code.types[j]!=T::Int&&code.types[j]!=T::Bool)return false;
    uint16_t base=static_cast<uint16_t>(out.types.size());out.types.insert(out.types.end(),code.types.begin(),code.types.end());
    if(parent_args){
        for(size_t j=0;j<code.arity;++j){RawLocalInstruction ins;ins.in={O::Move,uint16_t(base+j),(*parent_args)[j]};ins.type=code.types[j];out.instructions.push_back(ins);}
    }
    vector<size_t> positions(code.ins.size()+1),patches,returns;
    for(size_t j=0;j<code.ins.size();++j){
        positions[j]=out.instructions.size();const auto& original=code.ins[j];RawLocalInstruction ins;ins.in=original;
        auto& i=ins.in;auto translate=[&](uint16_t& r){r=uint16_t(r+base);};
        switch(i.op){
        case O::Call:{
            if(depth)return false;
            const auto& site=code.sites[i.a];auto target=local_lookup(scope,site.name);
            if(!target||target->type_id!=LVSId::Function||!target->bytecode()->local_code||
                !target->bytecode()->local_code->scalar_leaf||target->bytecode()->params.size()!=site.args.size())return false;
            vector<uint16_t> args;for(auto a:site.args)args.push_back(uint16_t(base+a));
            if(!raw_local_build(out,*target->bytecode()->local_code,target->scope(),depth+1,&args,uint16_t(base+i.d)))return false;
            ++out.calls;continue;}
        case O::Const:{const auto& c=code.constants[i.a];switch(c.kind){
            case K::Int:ins.constant.kind=R::Int;ins.constant.n=c.integer;break;
            case K::Bool:ins.constant.kind=R::Bool;ins.constant.n=c.integer;break;
            case K::Void:ins.constant.kind=R::Void;break;
            case K::Object:if(c.object->type_id!=LVSId::String)return false;ins.constant.kind=R::Str;ins.constant.s=c.object->sread();break;
            default:return false;
            }translate(i.d);break;}
        case O::Move:
            ins.type=code.types[i.d];
            // Only initial empty-list binding may coerce to a typed list.
            if(ins.type==T::List||ins.type==T::IntList){if(!j||code.ins[j-1].op!=O::List||code.ins[j-1].d!=i.a)return false;}
            translate(i.d);translate(i.a);break;
        case O::Binary:ins.type=i.c?code.types[i.d]:T::Any;translate(i.d);translate(i.a);translate(i.b);break;
        case O::Neg:case O::Not:translate(i.d);translate(i.a);break;
        case O::BranchCompare:case O::BranchModZero:translate(i.a);translate(i.b);patches.push_back(out.instructions.size());break;
        case O::JumpFalse:case O::JumpTrue:translate(i.a);patches.push_back(out.instructions.size());break;
        case O::Jump:patches.push_back(out.instructions.size());break;
        case O::BranchStringSet:translate(i.a);ins.table=&code.char_tables[i.b];patches.push_back(out.instructions.size());break;
        case O::List:
            if(!code.sites[i.a].args.empty()||out.list_count>=8)return false;
            // Literal must bind directly to a typed local. No list aliases,
            // collection arguments, escaping references or non-integer items.
            if(j+1>=code.ins.size()||code.ins[j+1].op!=O::Move||code.ins[j+1].a!=i.d||
               (code.types[code.ins[j+1].d]!=T::IntList&&code.types[code.ins[j+1].d]!=T::List))return false;
            i.a=static_cast<uint16_t>(out.list_count++);translate(i.d);break;
        case O::Index:translate(i.d);translate(i.a);translate(i.b);break;
        case O::Member:{
            const auto& site=code.sites[i.a];if(site.name=="len"&&site.args.empty())ins.member=RawLocalInstruction::Length;
            else if(site.name=="append"&&site.args.size()==1){ins.member=RawLocalInstruction::Append;ins.arg=uint16_t(base+site.args[0]);}
            else if(site.name=="sort"&&site.args.empty())ins.member=RawLocalInstruction::Sort;
            else if(site.name=="reverse"&&site.args.empty())ins.member=RawLocalInstruction::Reverse;
            else return false;
            translate(i.d);translate(i.b);break;}
        case O::EachStart:case O::EachNext:translate(i.d);translate(i.a);translate(i.b);if(i.op==O::EachNext)patches.push_back(out.instructions.size());break;
        case O::Return:translate(i.d);ins.type=code.result;
            if(parent_args){ins.return_to_parent=true;ins.return_reg=parent_result;returns.push_back(out.instructions.size());}break;
        case O::LoopStart:case O::Nop:break;
        default:return false;
        }
        out.instructions.push_back(ins);
    }
    positions.back()=out.instructions.size();
    for(auto at:patches){auto& jump=out.instructions[at].in.jump;if(jump>=positions.size())return false;if(jump<code.ins.size()&&code.ins[jump].op==O::Move&&(code.types[code.ins[jump].d]==T::IntList||code.types[code.ins[jump].d]==T::List))return false;jump=static_cast<uint16_t>(positions[jump]);}
    for(auto at:returns)out.instructions[at].in.jump=static_cast<uint16_t>(out.instructions.size());
    return true;
}
static bool raw_local_compare(lvm_local::Bin b,const RawLocalValue& x,const RawLocalValue& y,bool& result){
    using B=lvm_local::Bin;using R=RawLocalValue;
    if(x.kind==R::Int&&y.kind==R::Int){switch(b){case B::Eq:result=x.n==y.n;return true;case B::Ne:result=x.n!=y.n;return true;
        case B::Lt:result=x.n<y.n;return true;case B::Le:result=x.n<=y.n;return true;case B::Gt:result=x.n>y.n;return true;case B::Ge:result=x.n>=y.n;return true;default:return false;}}
    if(b!=B::Eq&&b!=B::Ne)return false;
    if(x.kind==R::Str&&y.kind==R::Str){result=(x.s==y.s)==(b==B::Eq);return true;}
    if(x.kind==R::Bool&&y.kind==R::Bool){result=(x.n==y.n)==(b==B::Eq);return true;}
    return false;
}
#include "lvm_local_jit.inc"
bool try_raw_local(const V& f,std::span<const V> args,V& result){
#if defined(__GNUC__) || defined(__clang__)
    using O=lvm_local::Op;using B=lvm_local::Bin;using T=lvm_local::Type;using R=RawLocalValue;
    const auto& code=*f->bytecode()->local_code;
    // Leave the mature short-function, scan, stride, and rank paths alone.
    // These are rejected by raw_local_build anyway; avoid even building a plan.
    if(code.acyclic||!code.scans.empty()||!code.strides.empty()||!code.externals.empty()||
       call_depth>=510||task_control::current||lumino_debug::active())return false;
    const bool jit=local_jit_requested();
    if(!jit&&!local_raw_requested())return false;
    RawLocalPlan plan;if(!raw_local_build(plan,code,f->scope()))return false;
    if(plan.instructions.size()>4096||plan.types.size()>384)return false;
    vector<R> r(plan.types.size());vector<vector<int64_t>> lists(plan.list_count);
    for(size_t j=0;j<args.size();++j){
        if(args[j]->type_id==LVSId::SmallInt&&code.types[j]==T::Int){r[j].kind=R::Int;r[j].n=args[j]->small_value();}
        else if(args[j]->type_id==LVSId::Bool&&code.types[j]==T::Bool){r[j].kind=R::Bool;r[j].n=args[j]->b();}
        else return false;
    }
#if (defined(__linux__) || defined(_WIN32)) && defined(__x86_64__) && !defined(__EMSCRIPTEN__)
    if(jit){
        auto original=r;
        RawJitFrame frame{r.data(),&lists,&plan};
        if(run_raw_jit(plan,frame)){
            result=code.result==T::Int?integer_small(frame.result):make_lumino_bool(frame.result!=0);
            lvm_local_ops+=frame.ops;vm_loops+=frame.loops;lvm_local_calls+=frame.calls;lvm_fast_calls+=frame.calls;
            if(local_raw_trace_requested())std::cerr<<"jit function "<<f->bytecode()->name<<" ops "<<frame.ops<<"\n";
            return true;
        }
        r=std::move(original);for(auto& list:lists)list.clear();
    }
#endif
    // Raw scalar values carry no shared_ptr traffic. On deoptimization,
    // the original function receives unchanged arguments and lexical scope.
    auto put=[&](uint16_t d,int64_t n,R::Kind k=R::Int){r[d].n=n;r[d].kind=k;};
    size_t pc=0;uint64_t ops=0,loops=0,raw_calls=0;
    while(pc<plan.instructions.size()){
        const auto& inst=plan.instructions[pc++];const auto& i=inst.in;++ops;
        switch(i.op){
        case O::Const:r[i.d]=inst.constant;break;
        case O::Move:if((r[i.a].kind==R::List&&inst.type==T::Any)||!raw_local_coerce(r[i.d],r[i.a],inst.type))return false;break;
        case O::Binary:{
            const auto& x=r[i.a];const auto& y=r[i.b];int64_t n;bool cmp;
            if(i.binary>=B::Eq&&i.binary<=B::Ge){
                if(!raw_local_compare(i.binary,x,y,cmp)||(inst.type!=T::Any&&inst.type!=T::Bool))return false;
                put(i.d,cmp,R::Bool);break;
            }
            if(x.kind!=R::Int||y.kind!=R::Int||(inst.type!=T::Any&&inst.type!=T::Int))return false;
            const int64_t a=x.n,b=y.n;
            switch(i.binary){
            case B::Add:if(__builtin_add_overflow(a,b,&n))return false;break;
            case B::Sub:if(__builtin_sub_overflow(a,b,&n))return false;break;
            case B::Mul:if(__builtin_mul_overflow(a,b,&n))return false;break;
            case B::Mod:case B::FloorDiv:if(!b||(a==INT64_MIN&&b==-1))return false;
                {auto q=a/b,m=a%b;if(m&&((m<0)!=(b<0))){--q;m+=b;}n=i.binary==B::Mod?m:q;}break;
            case B::BitAnd:n=a&b;break;case B::BitOr:n=a|b;break;case B::BitXor:n=a^b;break;
            default:return false;}
            put(i.d,n);break;}
        case O::Not:if(r[i.a].kind!=R::Int&&r[i.a].kind!=R::Bool)return false;put(i.d,!r[i.a].n,R::Bool);break;
        case O::Neg:if(r[i.a].kind!=R::Int||r[i.a].n==INT64_MIN)return false;put(i.d,-r[i.a].n);break;
        case O::Jump:pc=i.jump;break;
        case O::JumpFalse:case O::JumpTrue:if(r[i.a].kind!=R::Int&&r[i.a].kind!=R::Bool)return false;if((r[i.a].n!=0)==(i.op==O::JumpTrue))pc=i.jump;break;
        case O::BranchCompare:{bool yes;if(!raw_local_compare(i.binary,r[i.a],r[i.b],yes))return false;if(!yes)pc=i.jump;break;}
        case O::BranchModZero:{auto a=r[i.a],b=r[i.b];if(a.kind!=R::Int||b.kind!=R::Int||!b.n||(a.n==INT64_MIN&&b.n==-1))return false;if((a.n%b.n==0)!=(i.binary==B::Eq))pc=i.jump;break;}
        case O::BranchStringSet:{const auto& x=r[i.a];if(x.kind!=R::Str)return false;const auto& table=*inst.table;
            bool match=x.s.size()==1?table.ascii[static_cast<unsigned char>(x.s[0])]!=0:std::find(table.multi.begin(),table.multi.end(),x.s)!=table.multi.end();if(!match)pc=i.jump;break;}
        case O::List:lists[i.a].clear();put(i.d,i.a,R::List);break;
        case O::Index:{auto& a=r[i.a];auto& b=r[i.b];if(a.kind!=R::List||b.kind!=R::Int)return false;const auto& v=lists[a.n];auto n=b.n;if(n<0)n+=static_cast<int64_t>(v.size());if(n<0||static_cast<uint64_t>(n)>=v.size())return false;put(i.d,v[n]);break;}
        case O::Member:{auto& a=r[i.b];if(a.kind!=R::List)return false;auto& v=lists[a.n];
            switch(inst.member){case RawLocalInstruction::Length:put(i.d,static_cast<int64_t>(v.size()));break;
            case RawLocalInstruction::Append:if(r[inst.arg].kind!=R::Int||v.size()>=1048576)return false;v.push_back(r[inst.arg].n);put(i.d,0,R::Void);break;
            case RawLocalInstruction::Sort:std::sort(v.begin(),v.end());put(i.d,0,R::Void);break;
            case RawLocalInstruction::Reverse:std::reverse(v.begin(),v.end());put(i.d,0,R::Void);break;
            default:return false;}break;}
        case O::EachStart:if(r[i.a].kind!=R::Str)return false;r[i.d]=r[i.a];put(i.b,0);break;
        case O::EachNext:{const auto& s=r[i.a].s;size_t pos=static_cast<size_t>(r[i.b].n);
            if(pos>=s.size()){pc=i.jump;break;}size_t end=pos+1;while(end<s.size()&&(static_cast<unsigned char>(s[end])&0xc0)==0x80)++end;
            r[i.d].kind=R::Str;r[i.d].s=s.substr(pos,end-pos);put(i.b,static_cast<int64_t>(end));break;}
        case O::LoopStart:++loops;break;
        case O::Nop:break;
        case O::Return:{R value;if(!raw_local_coerce(value,r[i.d],inst.type))return false;
            if(inst.return_to_parent){++raw_calls;r[inst.return_reg]=value;pc=i.jump;break;}
            result=value.kind==R::Int?integer_small(value.n):make_lumino_bool(value.n!=0);
            lvm_local_ops+=ops;vm_loops+=loops;lvm_local_calls+=raw_calls;lvm_fast_calls+=raw_calls;if(local_raw_trace_requested())std::cerr<<"raw function "<<f->bytecode()->name<<" ops "<<ops<<"\n";return true;}
        default:return false;
        }
    }
#endif
    return false;
}
