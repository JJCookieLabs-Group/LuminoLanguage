#pragma once
// Register VM for eligible pure integer and string loops; public ABI unchanged.
#include "native_lvs.hpp"
namespace lumino_vm {
inline bool enabled(){const char* e=std::getenv("LUMINO_VM");return !e||string(e)!="0";}
using Reg=lumino_lvs::IntRegister;
using StringReg=lumino_lvs::StringValue;
enum class Op:unsigned char {Move,Add,Sub,Mul,Less,LessEq,Greater,GreaterEq,Eq,Ne,Jump,Halt,StrMove,StrConcat,StrTrim,StrLTrim,StrRTrim,StrUpper,StrLower,StrCapitalize,StrSwapcase};
struct Instruction {Op op;size_t d=0,a=0,b=0;};
struct Plan {
    S context;
    vector<Instruction> code;
    vector<Reg> regs;
    vector<Binding*> bindings;
    vector<unsigned char> dirty;
    map<string,size_t> slots;
    vector<StringReg> strings;
    vector<Binding*> string_bindings;
    vector<unsigned char> string_dirty;
    map<string,size_t> string_slots;
    bool smanip_ready;
    explicit Plan(S s,bool ready):context(std::move(s)),smanip_ready(ready){}
    size_t strreg(string value={},Binding* b=nullptr){
        size_t id=strings.size();strings.push_back({std::move(value)});string_bindings.push_back(b);string_dirty.push_back(0);return id;
    }
    bool resolve_string(const string& name,size_t& id){
        // A loop counter shadows any external binding of the same name.
        if(slots.count(name))return false;
        auto it=string_slots.find(name);if(it!=string_slots.end()){id=it->second;return true;}
        for(auto s=context;s;s=s->parent()){
            auto i=s->data.find(name);
            if(i!=s->data.end()){
                auto& b=i->second;
                if((b.type!="string"&&b.type!="str")||b.v->k()!="string")return false;
                id=strreg(b.v->s(),&b);string_slots.emplace(name,id);return true;
            }
            if(s->resolver)return false;
        }
        return false;
    }
    bool string_literal(N n,string& result){
        if(!n)return false;
        if(n->k()=="str"){result=n->t;return true;}
        if(n->k()!="format")return false;
        for(auto& child:n->a()){if(child->k()!="str")return false;result+=child->t;}
        return true;
    }
    bool string_expression(N n,size_t& id){
        if(!n)return false;
        if(n->k()=="name")return resolve_string(n->t,id);
        string literal;if(string_literal(n,literal)){id=strreg(std::move(literal));return true;}
        if(n->k()=="bin"&&n->t=="+"&&n->a().size()==2){
            size_t x,y;if(!string_expression(n->a()[0],x)||!string_expression(n->a()[1],y))return false;
            id=strreg();code.push_back({Op::StrConcat,id,x,y});return true;
        }
        if(n->k()!="call"||n->a().size()!=1)return false;
        auto f=n->a()[0];if(f->k()!="attr"||f->a().size()!=1)return false;
        auto base=f->a()[0];bool explicit_module=base->k()=="attr"&&base->t=="smanip"&&base->a().size()==1;
        if(explicit_module){if(!smanip_ready)return false;base=base->a()[0];}
        Op op;
        if(f->t=="trim"||f->t=="strip")op=Op::StrTrim;
        else if(f->t=="upper")op=Op::StrUpper;
        else if(f->t=="lower")op=Op::StrLower;
        else if(explicit_module&&f->t=="lstrip")op=Op::StrLTrim;
        else if(explicit_module&&f->t=="rstrip")op=Op::StrRTrim;
        else if(explicit_module&&f->t=="capitalize")op=Op::StrCapitalize;
        else if(explicit_module&&f->t=="swapcase")op=Op::StrSwapcase;
        else return false;
        size_t src;if(!string_expression(base,src))return false;
        id=strreg();code.push_back({op,id,src});return true;
    }
    bool string_statement(N n,size_t dst){
        if(string_bindings[dst]->constant)return false;
        if(n->t!="="&&n->t!="+=")return false;
        size_t src;if(!string_expression(n->a()[1],src))return false;
        code.push_back({n->t=="="?Op::StrMove:Op::StrConcat,dst,n->t=="="?src:dst,src});
        return true;
    }
    size_t reg(cpp_int value=0,Binding* b=nullptr){
        size_t id=regs.size();regs.emplace_back();regs.back().set(std::move(value));bindings.push_back(b);dirty.push_back(0);return id;
    }
    bool resolve(const string& name,size_t& id){
        auto it=slots.find(name);if(it!=slots.end()){id=it->second;return true;}
        for(auto s=context;s;s=s->parent()){
            auto i=s->data.find(name);
            if(i!=s->data.end()){
                auto& b=i->second;
                if(b.type!="int"||b.v->k()!="int")return false;
                id=reg(b.v->i(),&b);slots.emplace(name,id);return true;
            }
            if(s->resolver)return false;
        }
        return false;
    }
    bool literal(N n,cpp_int& result){
        if(!n)return false;
        if(n->k()=="num"&&!n->t.empty()&&n->t.find_first_not_of("0123456789")==string::npos){result=parseint(n->t);return true;}
        if(n->k()=="un"&&(n->t=="-"||n->t=="+")&&n->a().size()==1&&literal(n->a()[0],result)){if(n->t=="-")result=-result;return true;}
        return false;
    }
    bool expression(N n,size_t& id){
        if(!n)return false;
        if(n->k()=="name")return resolve(n->t,id);
        cpp_int v;if(literal(n,v)){id=reg(std::move(v));return true;}
        if(n->k()!="bin"||n->a().size()!=2)return false;
        Op op;if(n->t=="+")op=Op::Add;else if(n->t=="-")op=Op::Sub;else if(n->t=="*")op=Op::Mul;else return false;
        size_t x,y;if(!expression(n->a()[0],x)||!expression(n->a()[1],y))return false;
        id=reg();code.push_back({op,id,x,y});return true;
    }
    bool condition(N n,size_t& branch){
        if(!n||n->k()!="bin"||n->a().size()!=2)return false;
        Op op;if(n->t=="<")op=Op::Less;else if(n->t=="<=")op=Op::LessEq;else if(n->t==">")op=Op::Greater;else if(n->t==">=")op=Op::GreaterEq;else if(n->t=="==")op=Op::Eq;else if(n->t=="!=")op=Op::Ne;else return false;
        size_t x,y;if(!expression(n->a()[0],x)||!expression(n->a()[1],y))return false;
        branch=code.size();code.push_back({op,0,x,y});return true;
    }
    bool statement(N n){
        if(!n)return false;if(n->k()=="pass")return true;
        if(n->k()!="assign"||n->a().size()!=2||n->a()[0]->k()!="name")return false;
        size_t dst,src;if(!resolve(n->a()[0]->t,dst)){if(resolve_string(n->a()[0]->t,dst))return string_statement(n,dst);return false;}if(!expression(n->a()[1],src))return false;
        if(bindings[dst]&&bindings[dst]->constant)return false;
        Op op;if(n->t=="=")op=Op::Move;else if(n->t=="+=")op=Op::Add;else if(n->t=="-=")op=Op::Sub;else if(n->t=="*=")op=Op::Mul;else return false;
        code.push_back({op,dst,op==Op::Move?src:dst,src});return true;
    }
    bool compile(N n){
        bool isfor=n->k()=="for";
        if(!isfor&&n->k()!="while")return false;
        if(isfor){
            auto d=n->a()[0];cpp_int start;
            if(d->names!=vector<string>{"int"}||d->a().size()!=1||!literal(d->a()[0],start))return false;
            slots.emplace(d->t,reg(std::move(start)));
        }
        size_t top=code.size(),branch;
        if(!condition(n->a()[isfor?1:0],branch))return false;
        for(auto& st:n->a()[isfor?3:1]->a())if(!statement(st))return false;
        if(isfor&&!statement(n->a()[2]))return false;
        code.push_back({Op::Jump,top});
        code[branch].d=code.size();code.push_back({Op::Halt});return true;
    }
    static int compare(const Reg& a,const Reg& b){
        if(!a.wide()&&!b.wide())return a.small.value<b.small.value?-1:a.small.value>b.small.value?1:0;
        auto x=a.value(),y=b.value();return x<y?-1:x>y?1:0;
    }
    static void arithmetic(Op op,Reg& dest,const Reg& a,const Reg& b){
#if defined(__GNUC__) || defined(__clang__)
        if(!a.wide()&&!b.wide()){
            int64_t r=0;
            bool overflow=op==Op::Add?__builtin_add_overflow(a.small.value,b.small.value,&r):op==Op::Sub?__builtin_sub_overflow(a.small.value,b.small.value,&r):__builtin_mul_overflow(a.small.value,b.small.value,&r);
            if(!overflow){dest.set(r);return;}
        }
#endif
        auto x=a.value(),y=b.value();
        if(op==Op::Add)dest.set(cpp_int(x+y));else if(op==Op::Sub)dest.set(cpp_int(x-y));else dest.set(cpp_int(x*y));
    }
    void execute_string(const Instruction& ins){
        auto& dst=strings[ins.d].value;
        const auto& src=strings[ins.a].value;
        switch(ins.op){
        case Op::StrMove:if(ins.d!=ins.a)dst=src;break;
        case Op::StrConcat:{
            const auto& rhs=strings[ins.b].value;
            if(ins.d==ins.a)dst.append(rhs);
            else if(ins.d==ins.b){auto temp=src+rhs;dst=std::move(temp);}
            else {dst.assign(src);dst.append(rhs);}
            break;
        }
        case Op::StrTrim:case Op::StrLTrim:case Op::StrRTrim:{
            size_t p=ins.op==Op::StrRTrim?0:src.find_first_not_of(" \t\r\n");
            size_t q=ins.op==Op::StrLTrim?src.size():src.find_last_not_of(" \t\r\n");
            if(p==string::npos||q==string::npos)dst.clear();
            else dst.assign(src,p,ins.op==Op::StrLTrim?src.size()-p:q-p+1);
            break;
        }
        case Op::StrUpper:
            dst=src;for(char& c:dst)c=smanip_impl::upper(static_cast<unsigned char>(c));break;
        case Op::StrLower:
            dst=src;for(char& c:dst)c=smanip_impl::lower(static_cast<unsigned char>(c));break;
        case Op::StrCapitalize:
            dst=src;for(size_t i=0;i<dst.size();++i)dst[i]=i?smanip_impl::lower(static_cast<unsigned char>(dst[i])):smanip_impl::upper(static_cast<unsigned char>(dst[i]));break;
        case Op::StrSwapcase:
            dst=src;for(char& c:dst){unsigned char v=static_cast<unsigned char>(c);c=smanip_impl::up(v)?smanip_impl::lower(v):smanip_impl::upper(v);}break;
        default:throw Error("invalid string VM opcode");
        }
        string_dirty[ins.d]=1;
    }
    void flush(){
        for(size_t i=0;i<regs.size();++i)if(bindings[i]&&dirty[i])bindings[i]->v=integer(regs[i].value());
        for(size_t i=0;i<strings.size();++i)if(string_bindings[i]&&string_dirty[i])string_bindings[i]->v=text(strings[i].value);
    }
    void execute(){
        size_t pc=0;
        for(;;){
            const auto& ins=code[pc++];
            switch(ins.op){
            case Op::Move:
                if(ins.d!=ins.a){if(regs[ins.a].wide())regs[ins.d].set(regs[ins.a].value());else regs[ins.d].set(regs[ins.a].small.value);}
                dirty[ins.d]=1;break;
            case Op::Add:case Op::Sub:case Op::Mul:
                arithmetic(ins.op,regs[ins.d],regs[ins.a],regs[ins.b]);dirty[ins.d]=1;break;
            case Op::StrMove:case Op::StrConcat:case Op::StrTrim:case Op::StrLTrim:case Op::StrRTrim:case Op::StrUpper:case Op::StrLower:case Op::StrCapitalize:case Op::StrSwapcase:
                execute_string(ins);break;
            case Op::Jump:pc=ins.d;break;
            case Op::Halt:return;
            default:{
                int c=compare(regs[ins.a],regs[ins.b]);
                bool yes=ins.op==Op::Less?c<0:ins.op==Op::LessEq?c<=0:ins.op==Op::Greater?c>0:ins.op==Op::GreaterEq?c>=0:ins.op==Op::Eq?c==0:c!=0;
                if(!yes)pc=ins.d;break;
            }
            }
        }
    }
};
inline bool try_loop(N n,S s,bool smanip_ready){
    Plan p(s,smanip_ready);if(!p.compile(n))return false;
    // Only pure, validated operations; no user calls or observable mid-loop scope changes.
    // Preserve completed external assignments even if an allocation throws.
    try{p.execute();}catch(...){p.flush();throw;}
    p.flush();return true;
}
}
