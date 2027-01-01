#pragma once
#include "bytecode.hpp"
#include <iostream>
#include <unordered_map>
#include <unordered_set>
#include <memory>

// Native LMC2 wire format through Lumino 2.6.5, with a legacy subset executor.
namespace official {
using std::string; using std::vector;
inline constexpr size_t MAX=32*1024*1024;
inline void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(string("LMC2: ")+msg);}
struct Ins;
using Code=vector<Ins>;
struct Ins {
    Opcode op=Opcode::Nop;
    string t,u;
    uint32_t count=0,target=0,line=0;
    bool constant=false,site=false;
    Value value;
    std::optional<BigLiteral> wide_literal;
    vector<string> names,sources;
    vector<Code> blocks;
    unsigned kind=1;
    string member,receiver_name;
    Code receiver;
    vector<Code> args;
    explicit Ins(Opcode o=Opcode::Nop,string s=""):op(o),t(std::move(s)){}
};
inline Ins literal(Value v){Ins i(Opcode::Const);i.constant=true;i.value=std::move(v);return i;}
inline uint32_t crc(const Bytes& b,size_t start=0){
    uint32_t c=~0u;
    for(size_t j=start;j<b.size();++j){c^=b[j];for(int k=0;k<8;++k)c=(c>>1)^(0xedb88320u&(0u-(c&1u)));}
    return ~c;
}
inline bool is_lmc(const Bytes& b){const string m("LMC\0LVM\n",8);return b.size()>=8&&std::equal(m.begin(),m.end(),b.begin());}
struct Out:Writer{
    void var(uint64_t n){while(n>=128){byte(uint8_t(n)|128);n>>=7;}byte(uint8_t(n));}
    void raw(const Bytes& b){code.insert(code.end(),b.begin(),b.end());}
    void raw(const string& s){code.insert(code.end(),s.begin(),s.end());}
};
struct In:Reader {
    explicit In(const Bytes& b):Reader{b}{}
    uint64_t var(){uint64_t n=0;for(unsigned s=0;s<=63;s+=7){auto v=byte();check(s!=63||v<=1,"varint overflow");n|=uint64_t(v&127)<<s;if(!(v&128)){check(!s||v,"noncanonical varint");return n;}}throw std::runtime_error("LMC2: varint overflow");}
    size_t bound(size_t max=LIMIT){auto n=var();check(n<=max,"field exceeds limit");return size_t(n);}
    size_t remaining()const{return code.size()-ip;}
};
struct Encoder {
    Out body;
    vector<string> strings;
    vector<Bytes> constants;
    size_t intern(const string& s){if(s.empty())return 0;auto it=std::find(strings.begin(),strings.end(),s);if(it!=strings.end())return size_t(it-strings.begin())+1;strings.push_back(s);return strings.size();}
    void text(const string& s){body.var(intern(s));}
    void names(const vector<string>& a){body.var(a.size());for(auto& x:a)text(x);}
    size_t constant(const Ins& i){
        Out c;const auto& v=i.value;
        if(i.wide_literal){
            // Canonical BigInt tag, sign and little-endian magnitude.
            const auto& n=*i.wide_literal;const auto& bytes=n.magnitude;
            check(!bytes.empty()&&bytes.back()!=0&&bytes.size()<=BIG_LITERAL_MAX_BYTES,"invalid bigint magnitude");
            c.byte(6);c.byte(n.negative);c.var(bytes.size());c.raw(bytes);
        }else switch(v.data.index()){
            case 0:c.byte(1);break;
            case 1:{c.byte(5);auto x=v.integer();c.var((uint64_t(x)<<1)^(0u-uint64_t(x<0)));break;}
            case 2:{c.byte(7);uint64_t bits;double d=v.number();std::memcpy(&bits,&d,8);c.u64(bits);break;}
            case 3:c.byte(v.truth()?4:3);break;
            case 4:c.byte(8);c.var(intern(v.text()));break;
            default:check(false,"unsupported constant");
        }
        auto it=std::find(constants.begin(),constants.end(),c.code);if(it!=constants.end())return size_t(it-constants.begin());
        constants.push_back(std::move(c.code));return constants.size()-1;
    }
    void program(const Code& p,unsigned depth=0){
        check(depth<=128,"nested program too deep");body.var(p.size()+1);
        for(auto& i:p){
            body.byte(uint8_t(i.op));
            unsigned m=(!i.t.empty()?1:0)|(!i.u.empty()?2:0)|(i.count?4:0)|(i.target?8:0)|(i.line?16:0)|(i.constant?32:0)|(!i.names.empty()?64:0)|(!i.sources.empty()?128:0)|(!i.blocks.empty()?256:0)|(i.site?1024:0);
            body.var(m);
            if(m&1)text(i.t);
            if(m&2)text(i.u);
            if(m&4)body.var(i.count);
            if(m&8)body.var(i.target);
            if(m&16)body.var(i.line);
            if(m&32)body.var(constant(i));
            if(m&64)names(i.names);
            if(m&128)names(i.sources);
            if(m&256){body.var(i.blocks.size());for(auto& b:i.blocks)program(b,depth+1);}
            if(i.site){body.byte(i.kind);text(i.member);text(i.receiver_name);program(i.receiver,depth+1);body.var(i.args.size());for(auto& a:i.args){body.byte(0);program(a,depth+1);}}
        }
    }
    Bytes encode(const Code& p){
        program(p);Out payload;payload.var(strings.size());for(auto& s:strings){payload.var(s.size());payload.raw(s);}
        payload.var(constants.size());for(auto& c:constants)payload.raw(c);payload.raw(body.code);
        check(payload.code.size()<=MAX,"payload too large");
        Out file;file.raw(string("LMC\0LVM\n",8));file.u32(2);file.u32(0);file.u32(uint32_t(payload.code.size()));file.u32(crc(payload.code));file.raw(payload.code);return file.code;
    }
};
struct PoolConstant {Value value;std::optional<BigLiteral> wide;};
struct Decoder {
    In r;
    vector<string> strings{""};
    vector<PoolConstant> constants;
    size_t budget=LIMIT;
    explicit Decoder(const Bytes& b):r(b){}
    size_t items(){auto n=r.bound();check(n<=budget&&n<=r.remaining(),"section exceeds limit");budget-=n;return n;}
    string text(){return strings.at(r.bound(strings.size()-1));}
    vector<string> names(){vector<string>a;auto n=items();while(n--)a.push_back(text());return a;}
    PoolConstant constant(){
        switch(r.byte()){
            case 1:return {Value(),{}};
            case 3:return {Value(false),{}};
            case 4:return {Value(true),{}};
            case 5:{auto n=r.var();return {Value((n&1)?-int64_t(n>>1)-1:int64_t(n>>1)),{}};}
            case 6:{auto sign=r.byte();auto len=r.bound(BIG_LITERAL_MAX_BYTES);
                check(sign<=1&&len>0&&len<=r.remaining(),"invalid bigint magnitude");
                BigLiteral n{sign!=0,{}};n.magnitude.reserve(len);
                for(size_t j=0;j<len;j++)n.magnitude.push_back(r.byte());
                check(n.magnitude.back()!=0,"invalid bigint magnitude");return {Value(),std::move(n)};}
            case 7:{auto bits=r.u64();double d;std::memcpy(&d,&bits,8);return {Value(d),{}};}
            case 8:return {Value(text()),{}};
            default:throw std::runtime_error("LMC2: unsupported constant (BigInt/UNSET)");
        }
    }
    Code program(unsigned depth=0,bool optional=false){
        check(depth<=128,"nested program too deep");auto sz=r.bound(LIMIT+1);
        if(!sz){check(optional,"missing code");return {};}
        auto n=sz-1;check(n<=budget&&n<=r.remaining(),"instruction limit");budget-=n;
        Code p;
        while(n--){
            auto op=r.byte();check(op<46&&op!=39,"invalid canonical opcode");Ins i(static_cast<Opcode>(op));
            auto m=r.bound(2047);
            if(m&1)i.t=text();
            if(m&2)i.u=text();
            if(m&4)i.count=uint32_t(r.bound());
            if(m&8)i.target=uint32_t(r.bound());
            if(m&16)i.line=uint32_t(r.bound(INT32_MAX));
            if(m&32){check(!constants.empty(),"missing constants");i.constant=true;const auto& c=constants.at(r.bound(constants.size()-1));i.value=c.value;i.wide_literal=c.wide;}
            if(m&64)i.names=names();
            if(m&128)i.sources=names();
            if(m&256){auto k=items();while(k--)i.blocks.push_back(program(depth+1,true));}
            check(!(m&512),"DEFINE/CLOSURE not supported by this VM");
            if(m&1024){
                i.site=true;i.kind=r.byte();check(i.kind==0||i.kind==1||i.kind==9,"only direct and member call sites supported");i.member=text();i.receiver_name=text();i.receiver=program(depth+1);
                auto k=items();while(k--){auto f=r.byte();check(!(f&~14u),"named/callback args not supported");if(f&8)text();i.args.push_back(program(depth+1));}
            }
            p.push_back(std::move(i));
        }
        return p;
    }
    Code decode(){
        check(is_lmc(r.code)&&r.code.size()>=24&&r.code.size()<=MAX+24,"bad header");r.ip=8;
        check(r.u32()==2,"only format 2 supported");check(r.u32()==0,"only modern syntax supported");auto n=r.u32(),c=r.u32();
        check(n==r.remaining()&&c==crc(r.code,24),"length/CRC mismatch");
        auto ns=items();while(ns--){auto len=r.bound(4*1024*1024);check(len&&len<=r.remaining(),"bad string");string s(r.code.begin()+r.ip,r.code.begin()+r.ip+len);r.ip+=len;strings.push_back(std::move(s));}
        auto nc=items();while(nc--)constants.push_back(constant());
        auto p=program();check(!r.remaining(),"trailing bytes");return p;
    }
};
inline Ins call(string module,string function,vector<Code> args={}){
    Ins i(Opcode::Call);i.site=true;i.member=std::move(function);i.receiver_name=module;i.receiver.emplace_back(Opcode::Load,std::move(module));i.args=std::move(args);return i;
}
inline Ins direct_call(string name,vector<Code> args={}){
    Ins i(Opcode::Call);i.site=true;i.kind=0;i.receiver.emplace_back(Opcode::Load,std::move(name));i.args=std::move(args);return i;
}
inline bool identifier(const string& s){
    auto alpha=[](char c){return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||c=='_';};
    return !s.empty()&&alpha(s[0])&&std::all_of(s.begin(),s.end(),[&](char c){return alpha(c)||(c>='0'&&c<='9');});
}
inline Ins declaration(string name){Ins i(Opcode::Declare,std::move(name));i.names={"any"};i.count=1;return i;}
inline void import(Code& p,const string& name){Ins i(Opcode::Import,name);i.u=name;p.push_back(i);p.push_back(call(name,"init"));p.emplace_back(Opcode::Pop);}
inline void validate(const Code& p,int result=0,unsigned depth=0){
    check(depth<=128,"nested program too deep");
    vector<int> h(p.size()+1,-1);h[0]=0;
    auto edge=[&](size_t pc,int n){check(pc<=p.size()&&n>=0&&n<=65536,"bad stack or jump");check(h[pc]<0||h[pc]==n,"inconsistent stack");h[pc]=n;};
    for(size_t pc=0;pc<p.size();++pc){
        auto& i=p[pc];int pop=0,push=0;bool jump=false;
        check(i.constant==(i.op==Opcode::Const)&&i.site==(i.op==Opcode::Call),"unexpected constant/call site");
        if(i.op!=Opcode::While)check(i.blocks.empty(),"unsupported child blocks");
        switch(i.op){
            case Opcode::Const:case Opcode::Load:push=1;break;
            case Opcode::Unary:case Opcode::Truth:case Opcode::GetAttr:pop=push=1;break;
            case Opcode::Binary:case Opcode::GetIndex:pop=2;push=1;break;
            case Opcode::SetIndex:pop=3;break;
            case Opcode::Format:case Opcode::List:case Opcode::Tuple:case Opcode::Set:case Opcode::Dict:case Opcode::CallNamedDirect:
                check(i.op!=Opcode::Dict||i.count%2==0,"odd dict operands");pop=int(i.count);push=1;break;
            case Opcode::Declare:case Opcode::Store:case Opcode::CompoundName:case Opcode::Pop:pop=1;break;
            case Opcode::Import:check(!i.t.empty()&&!i.u.empty(),"bad import");break;
            case Opcode::ImportDefault:
                check(identifier(i.t)&&(i.t==i.u||i.u=="."+i.t)&&i.count==0&&i.target==0&&i.names.empty()&&i.sources.empty(),"bad IMPORT_DEFAULT module or alias");break;
            case Opcode::Nop:break;
            case Opcode::Jump:case Opcode::JumpTrue:case Opcode::JumpFalse:
                check(i.target>pc&&i.target<=p.size(),"canonical jumps must be forward");jump=true;break;
            case Opcode::Call:
                check(i.receiver.size()==1&&i.receiver[0].op==Opcode::Load,"only simple direct/member calls supported");
                check(i.kind==0?(i.member.empty()&&i.receiver_name.empty()):!i.member.empty(),"invalid call site fields");
                validate(i.receiver,1,depth+1);
                for(auto& a:i.args)validate(a,1,depth+1);
                push=1;break;
            case Opcode::While:
                check(i.blocks.size()==2,"WHILE requires condition and body");
                validate(i.blocks[0],1,depth+1);validate(i.blocks[1],0,depth+1);break;
            case Opcode::Special:
                check((i.t=="exit"&&i.count<=1)||(i.t=="assert"&&(i.count==1||i.count==2))||(i.t=="raise"&&i.count==1),"invalid special");pop=int(i.count);break;
            default:throw std::runtime_error("LMC2: unsupported opcode "+string(info(i.op).name));
        }
        if(h[pc]<0)continue;
        check(h[pc]>=pop,"stack underflow");
        int n=h[pc]-pop+push;
        if(jump){check(i.op==Opcode::Jump||n>0,"empty conditional stack");edge(i.target,n);if(i.op==Opcode::Jump)continue;}
        edge(pc+1,n);
    }
    check(h.back()==result,"incorrect final stack height");
}
struct Exit{int code;};
inline string display(const Value& v){
    auto t=v.str();
    if(v.data.index()==2&&std::isfinite(v.number())&&t.find_first_of(".eE")==string::npos)t+=".0";
    return t;
}
struct Machine{
    std::unordered_map<string,Value> vars;
    std::unordered_map<string,string> modules;
    std::unordered_set<string> initialized;
    Value native(const string& alias,const string& name,const vector<Value>& args){
        auto it=modules.find(alias);check(it!=modules.end(),"module not imported");auto& module=it->second;
        if(name=="init"){check(args.empty(),"init takes no args");initialized.insert(module);return Value();}
        check(initialized.count(module),"module not initialized");
        if(module=="Console"&&(name=="println"||name=="print")){
            for(auto& a:args)std::cout<<display(a);
            if(name=="println")std::cout<<"\n";
            return Value();
        }
        if(module=="math"&&args.size()==1){
            auto a=args[0].number();
            if(name=="sqrt"){check(a>=0,"sqrt domain");return Value(std::sqrt(a));}
            if(name=="sin")return Value(std::sin(a));
            if(name=="cos")return Value(std::cos(a));
            if(name=="abs")return Value(std::abs(a));
        }
        throw std::runtime_error("LMC2: unsupported native call "+module+"."+name);
    }
    Value run(const Code& p,unsigned depth=0){
        check(depth<=128,"call depth exceeded");vector<Value> s;
        auto pop=[&](){check(!s.empty(),"stack underflow");auto v=std::move(s.back());s.pop_back();return v;};
        auto take=[&](size_t n){check(n<=s.size(),"stack underflow");vector<Value> a(s.end()-n,s.end());s.resize(s.size()-n);return a;};
        for(size_t pc=0;pc<p.size();){
            auto& i=p[pc++];
            switch(i.op){
                case Opcode::Const:s.push_back(i.value);break;
                case Opcode::Load:s.push_back(vars.at(i.t));break;
                case Opcode::Declare:{auto v=pop();check(!vars.count(i.t),"duplicate declaration");vars.emplace(i.t,std::move(v));break;}
                case Opcode::Store:{auto v=pop();vars.at(i.t)=std::move(v);break;}
                case Opcode::CompoundName:{auto v=pop();auto& x=vars.at(i.t);x=binary(i.u,x,v);break;}
                case Opcode::Unary:{auto v=pop();s.push_back(unary(i.t,v));break;}
                case Opcode::Binary:{auto b=pop(),a=pop();s.push_back(binary(i.t,a,b));break;}
                case Opcode::Truth:s.emplace_back(pop().truth());break;
                case Opcode::Pop:pop();break;
                case Opcode::Jump:pc=i.target;break;
                case Opcode::JumpTrue:if(s.back().truth())pc=i.target;break;
                case Opcode::JumpFalse:if(!s.back().truth())pc=i.target;break;
                case Opcode::Format:{string t;for(auto& x:take(i.count))t+=x.str();s.emplace_back(t);break;}
                case Opcode::List:case Opcode::Tuple:case Opcode::Set:{
                    auto a=take(i.count);auto kind=i.op==Opcode::Tuple?Value::Kind::Tuple:i.op==Opcode::Set?Value::Kind::Set:Value::Kind::List;
                    if(kind==Value::Kind::Set){Value::Array u;for(auto& x:a)if(std::find(u.begin(),u.end(),x)==u.end())u.push_back(x);a=std::move(u);}
                    s.emplace_back(std::move(a),kind);break;}
                case Opcode::Dict:{auto a=take(i.count);Value::Dict d;for(size_t j=0;j<a.size();j+=2)d[a[j].text()]=a[j+1];s.emplace_back(d);break;}
                case Opcode::GetIndex:{auto key=pop(),obj=pop();if(auto d=std::get_if<Value::Dict>(&obj.data))s.push_back(d->at(key.text()));
                    else if(auto a=std::get_if<Value::Array>(&obj.data)){check(obj.kind!=Value::Kind::Set,"set not indexable");s.push_back(a->at(size_t(key.integer())));}
                    else {auto& x=obj.text();auto k=size_t(key.integer());check(k<x.size(),"index out of range");s.emplace_back(x.substr(k,1));}break;}
                case Opcode::Import:check(i.t=="Console"||i.t=="math","only Console/math supported");modules[i.u]=i.t;break;
                case Opcode::Call:{vector<Value> a;for(auto& x:i.args)a.push_back(run(x,depth+1));s.push_back(native(i.receiver[0].t,i.member,a));break;}
                case Opcode::While:
                    while(run(i.blocks[0],depth+1).truth()){
                        std::unordered_set<string> before;for(auto& x:vars)before.insert(x.first);
                        run(i.blocks[1],depth+1);
                        for(auto it=vars.begin();it!=vars.end();)if(!before.count(it->first))it=vars.erase(it);else ++it;
                    }
                    break;
                case Opcode::Special:{auto a=take(i.count);if(i.t=="exit")throw Exit{a.empty()?0:int(a[0].integer())};if(i.t=="raise")throw std::runtime_error(a[0].str());check(a[0].truth(),"assertion failed");break;}
                case Opcode::Nop:break;
                default:throw std::runtime_error("LMC2: unsupported opcode");
            }
        }
        return s.empty()?Value():s.back();
    }
};
inline void check_executable(const Code& p){
    for(auto& i:p){
        if(i.op==Opcode::ImportDefault||i.op==Opcode::GetAttr||i.op==Opcode::SetIndex||i.op==Opcode::CallNamedDirect||i.wide_literal||
           (i.op==Opcode::Import&&i.t!="Console"&&i.t!="math")||
           (i.op==Opcode::Declare&&std::any_of(i.names.begin(),i.names.end(),fixed_annotation))||
           (i.site&&i.kind==0))
            throw std::runtime_error("LMC2: use Lumino 2.6.5 for native execution; standalone VM supports the previous subset");
        for(auto& b:i.blocks)check_executable(b);
        if(i.site){check_executable(i.receiver);for(auto& a:i.args)check_executable(a);}
    }
}
inline int execute(const Code& p){validate(p);check_executable(p);try{Machine m;m.run(p);return 0;}catch(Exit e){return e.code;}}
inline void disassemble(const Code& p,string indent=""){
    for(size_t j=0;j<p.size();++j){auto& i=p[j];std::cout<<indent<<j<<" "<<info(i.op).name;
        if(i.constant){std::cout<<" ";if(i.wide_literal)std::cout<<decimal_text(*i.wide_literal);else std::cout<<(i.value.data.index()==4?("\""+i.value.text()+"\""):i.value.str());}
        if(!i.t.empty())std::cout<<" "<<i.t;
        if(!i.u.empty())std::cout<<" "<<i.u;
        if(i.op==Opcode::Declare)for(auto& name:i.names)std::cout<<" "<<name;
        if(i.count)std::cout<<" "<<i.count;
        if(i.target)std::cout<<" -> "<<i.target;
        if(i.site)std::cout<<" "<<(i.kind==0?i.receiver[0].t:i.receiver_name+"."+i.member);
        std::cout<<"\n";
        if(i.site){disassemble(i.receiver,indent+"  ");for(auto& a:i.args)disassemble(a,indent+"  ");}
        for(auto& b:i.blocks)disassemble(b,indent+"  ");
    }
}
// Lower the original easy stack assembly into validated canonical instructions.
// Official STORE consumes its value; restore it with LOAD for legacy STORE TOP.
inline Code lower(const Program& source){
    Code p;std::unordered_set<string> declared,imported,wildcard;
    bool console=false,default_console=false;
    for(auto& i:source){
        if(i.op==Opcode::Call&&(i.text=="print"||i.text=="println"))console=true;
        if(i.op==Opcode::ImportDefault&&i.text=="Console"&&i.names.empty())default_console=true;
    }
    if(default_console)console=false;
    if(console){import(p,"Console");imported.insert("Console");}
    vector<size_t> positions(source.size()+1);
    vector<std::pair<size_t,size_t>> jumps;
    for(size_t j=0;j<source.size();++j){
        auto& i=source[j];positions[j]=p.size();Ins c(i.op,i.text);c.count=i.count;c.line=uint32_t(j+1);
        switch(i.op){
            case Opcode::Const:c.constant=true;c.value=i.value;c.wide_literal=i.wide_literal;break;
            case Opcode::Store:case Opcode::Declare:{
                check(!i.text.empty()&&i.text.rfind("__lmcx_",0)!=0,"invalid or reserved variable name");
                bool fresh=declared.insert(i.text).second;
                check(i.op!=Opcode::Declare||fresh,"duplicate declaration");
                c=fresh?declaration(i.text):Ins(Opcode::Store,i.text);if(!i.names.empty())c.names=i.names;c.line=uint32_t(j+1);p.push_back(c);p.emplace_back(Opcode::Load,i.text);continue;}
            case Opcode::Import:{string name=i.text;if(name.size()>1&&name.front()=='"'&&name.back()=='"')name=name.substr(1,name.size()-2);
                check(name=="Console"||name=="math"||name=="systcm","only Console/math/systcm imports supported");
                if(imported.insert(name).second)import(p,name);
                continue;}
            case Opcode::ImportDefault:{
                check(identifier(i.text),"invalid IMPORT_DEFAULT module");bool dot=!i.names.empty();c.u=dot?"."+i.text:i.text;p.push_back(c);
                imported.insert(i.text);if(dot)imported.insert(".");else wildcard.insert(i.text);continue;}
            case Opcode::Call:{
                string mod="Console",name=i.text;auto dot=name.find('.');
                bool bare=dot==string::npos;
                if(!bare){mod=dot==0?".":name.substr(0,dot);name=name.substr(dot+1);}
                bool direct=bare&&!wildcard.empty()&&((name!="print"&&name!="println")||wildcard.count("Console"));
                if(!direct){
                    check(imported.count(mod),"module not imported");
                    check(identifier(name),"invalid function name");
                    check(name=="init"||mod=="."||mod=="systcm"||wildcard.count(mod)||
                          (mod=="Console"&&(name=="print"||name=="println"))||
                          (mod=="math"&&(name=="sqrt"||name=="sin"||name=="cos"||name=="abs")),"unsupported builtin");
                }else check(identifier(name),"invalid direct function name");
                vector<Code> args(i.count);
                for(size_t k=i.count;k>0;--k){string tmp="__lmcx_"+std::to_string(j)+"_"+std::to_string(k);p.push_back(declaration(tmp));args[k-1].emplace_back(Opcode::Load,tmp);}
                p.push_back(direct?direct_call(name,std::move(args)):call(mod,name,std::move(args)));
                if(name=="init"||((name=="print"||name=="println")&&(direct||mod=="Console"||mod==".")))p.emplace_back(Opcode::Pop);
                continue;}
            case Opcode::Jump:case Opcode::JumpTrue:case Opcode::JumpFalse:
                check(i.target>j&&i.target<source.size(),"backward jumps not valid LMC2; use structured WHILE in Lumino or --compile-x");jumps.emplace_back(p.size(),i.target);break;
            case Opcode::SetIndex:{
                // LASM consumes object,key,value and returns the object.
                // Native LumVM consumes value,object,key with no stack result.
                string temp="__lmcx_"+std::to_string(j)+"_index_";
                p.push_back(declaration(temp+"value"));p.push_back(declaration(temp+"key"));p.push_back(declaration(temp+"object"));
                p.emplace_back(Opcode::Load,temp+"value");p.emplace_back(Opcode::Load,temp+"object");p.emplace_back(Opcode::Load,temp+"key");
                p.push_back(c);p.emplace_back(Opcode::Load,temp+"object");continue;}
            case Opcode::Dict:check(i.count<=LIMIT/2,"dict count");c.count*=2;break;
            case Opcode::Special:c.count=i.text=="exit"?0:1;break;
            case Opcode::Load:case Opcode::Unary:case Opcode::Binary:case Opcode::Truth:case Opcode::Pop:case Opcode::Format:case Opcode::List:case Opcode::Tuple:case Opcode::Set:case Opcode::GetIndex:case Opcode::GetAttr:case Opcode::Nop:break;
            default:throw std::runtime_error("LMC2: assembler cannot lower "+string(info(i.op).name));
        }
        p.push_back(std::move(c));
    }
    positions.back()=p.size();for(auto& j:jumps)p[j.first].target=uint32_t(positions[j.second]);
    validate(p);return p;
}
} // namespace official
