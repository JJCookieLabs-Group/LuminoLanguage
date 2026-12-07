#pragma once
// Experimental register VM for pure integer loops; no public ABI changes.
namespace lumino_vm {
inline bool enabled(){const char* e=std::getenv("LUMINO_VM");return !e||string(e)!="0";}
struct Reg {
    long long small=0;
    cpp_int large=0;
    bool wide=false;
    cpp_int value() const {return wide?large:cpp_int(small);}
    void set(long long n){small=n;wide=false;}
    void set(cpp_int n){
        if(n>=LLONG_MIN&&n<=LLONG_MAX)set(n.convert_to<long long>());
        else {large=std::move(n);wide=true;}
    }
};
enum class Op:unsigned char {Move,Add,Sub,Mul,Less,LessEq,Greater,GreaterEq,Eq,Ne,Jump,Halt};
struct Instruction {Op op;size_t d=0,a=0,b=0;};
struct Plan {
    S context;
    vector<Instruction> code;
    vector<Reg> regs;
    vector<Binding*> bindings;
    vector<unsigned char> dirty;
    map<string,size_t> slots;
    explicit Plan(S s):context(std::move(s)){}
    size_t reg(cpp_int value=0,Binding* b=nullptr){
        size_t id=regs.size();regs.emplace_back();regs.back().set(std::move(value));bindings.push_back(b);dirty.push_back(0);return id;
    }
    bool resolve(const string& name,size_t& id){
        auto it=slots.find(name);if(it!=slots.end()){id=it->second;return true;}
        for(auto s=context;s;s=s->parent){
            auto i=s->data.find(name);
            if(i!=s->data.end()){
                auto& b=i->second;
                if(b.type!="int"||b.v->k!="int")return false;
                id=reg(b.v->i,&b);slots.emplace(name,id);return true;
            }
            if(s->resolver)return false;
        }
        return false;
    }
    bool literal(N n,cpp_int& result){
        if(!n)return false;
        if(n->k=="num"&&!n->t.empty()&&n->t.find_first_not_of("0123456789")==string::npos){result=parseint(n->t);return true;}
        if(n->k=="un"&&(n->t=="-"||n->t=="+")&&n->a.size()==1&&literal(n->a[0],result)){if(n->t=="-")result=-result;return true;}
        return false;
    }
    bool expression(N n,size_t& id){
        if(!n)return false;
        if(n->k=="name")return resolve(n->t,id);
        cpp_int v;if(literal(n,v)){id=reg(std::move(v));return true;}
        if(n->k!="bin"||n->a.size()!=2)return false;
        Op op;if(n->t=="+")op=Op::Add;else if(n->t=="-")op=Op::Sub;else if(n->t=="*")op=Op::Mul;else return false;
        size_t x,y;if(!expression(n->a[0],x)||!expression(n->a[1],y))return false;
        id=reg();code.push_back({op,id,x,y});return true;
    }
    bool condition(N n,size_t& branch){
        if(!n||n->k!="bin"||n->a.size()!=2)return false;
        Op op;if(n->t=="<")op=Op::Less;else if(n->t=="<=")op=Op::LessEq;else if(n->t==">")op=Op::Greater;else if(n->t==">=")op=Op::GreaterEq;else if(n->t=="==")op=Op::Eq;else if(n->t=="!=")op=Op::Ne;else return false;
        size_t x,y;if(!expression(n->a[0],x)||!expression(n->a[1],y))return false;
        branch=code.size();code.push_back({op,0,x,y});return true;
    }
    bool statement(N n){
        if(!n)return false;if(n->k=="pass")return true;
        if(n->k!="assign"||n->a.size()!=2||n->a[0]->k!="name")return false;
        size_t dst,src;if(!resolve(n->a[0]->t,dst)||!expression(n->a[1],src))return false;
        if(bindings[dst]&&bindings[dst]->constant)return false;
        Op op;if(n->t=="=")op=Op::Move;else if(n->t=="+=")op=Op::Add;else if(n->t=="-=")op=Op::Sub;else if(n->t=="*=")op=Op::Mul;else return false;
        code.push_back({op,dst,op==Op::Move?src:dst,src});return true;
    }
    bool compile(N n){
        bool isfor=n->k=="for";
        if(!isfor&&n->k!="while")return false;
        if(isfor){
            auto d=n->a[0];cpp_int start;
            if(d->names!=vector<string>{"int"}||d->a.size()!=1||!literal(d->a[0],start))return false;
            slots.emplace(d->t,reg(std::move(start)));
        }
        size_t top=code.size(),branch;
        if(!condition(n->a[isfor?1:0],branch))return false;
        for(auto& st:n->a[isfor?3:1]->a)if(!statement(st))return false;
        if(isfor&&!statement(n->a[2]))return false;
        code.push_back({Op::Jump,top});
        code[branch].d=code.size();code.push_back({Op::Halt});return true;
    }
    static int compare(const Reg& a,const Reg& b){
        if(!a.wide&&!b.wide)return a.small<b.small?-1:a.small>b.small?1:0;
        auto x=a.value(),y=b.value();return x<y?-1:x>y?1:0;
    }
    static void arithmetic(Op op,Reg& dest,const Reg& a,const Reg& b){
#if defined(__GNUC__) || defined(__clang__)
        if(!a.wide&&!b.wide){
            long long r=0;
            bool overflow=op==Op::Add?__builtin_add_overflow(a.small,b.small,&r):op==Op::Sub?__builtin_sub_overflow(a.small,b.small,&r):__builtin_mul_overflow(a.small,b.small,&r);
            if(!overflow){dest.set(r);return;}
        }
#endif
        auto x=a.value(),y=b.value();
        if(op==Op::Add)dest.set(cpp_int(x+y));else if(op==Op::Sub)dest.set(cpp_int(x-y));else dest.set(cpp_int(x*y));
    }
    void flush(){
        for(size_t i=0;i<regs.size();++i)if(bindings[i]&&dirty[i])bindings[i]->v=integer(regs[i].value());
    }
    void execute(){
        size_t pc=0;
        for(;;){
            const auto& ins=code[pc++];
            switch(ins.op){
            case Op::Move:
                if(ins.d!=ins.a){if(regs[ins.a].wide)regs[ins.d].set(regs[ins.a].value());else regs[ins.d].set(regs[ins.a].small);}
                dirty[ins.d]=1;break;
            case Op::Add:case Op::Sub:case Op::Mul:
                arithmetic(ins.op,regs[ins.d],regs[ins.a],regs[ins.b]);dirty[ins.d]=1;break;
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
inline bool try_loop(N n,S s){
    Plan p(s);if(!p.compile(n))return false;
    // The supported subset has no calls, scope changes, or observable mid-loop state.
    // Preserve completed external assignments even if an allocation throws.
    try{p.execute();}catch(...){p.flush();throw;}
    p.flush();return true;
}
}
