#pragma once
// LMC1/LMC2: platform-neutral, canonical LumVM instructions, not source text.
// Optimized recipes are derived from validated canonical instructions.
#include <array>
#include <string_view>
namespace lmc {
using namespace lvm;
inline constexpr uint32_t version=2, max_size=32*1024*1024, max_items=1000000, max_string=4*1024*1024;
inline constexpr char magic[8]={'L','M','C','\0','L','V','M','\n'};
[[noreturn]] inline void fail(const string& why){throw Error("LMC: "+why);}
inline uint32_t checksum(string_view s){
    static constexpr auto table=[](){std::array<uint32_t,256> a{};for(uint32_t i=0;i<256;++i){uint32_t c=i;for(int j=0;j<8;++j)c=(c>>1)^(0xedb88320u&(0u-(c&1u)));a[i]=c;}return a;}();
    uint32_t c=0xffffffffu;for(unsigned char b:s)c=(c>>8)^table[(c^b)&255];return c^0xffffffffu;
}
struct Writer {
    string b;
    void byte(unsigned x){if(b.size()>=max_size)fail("file too large");b.push_back(char(x));}
    void u32(size_t n){if(n>UINT32_MAX)fail("integer field too large");for(int j=0;j<4;++j)byte(unsigned(n>>(8*j)));}
    void u64(uint64_t n){for(int j=0;j<8;++j)byte(unsigned(n>>(8*j)));}
    void str(const string& s){if(s.size()>max_string||b.size()+s.size()+4>max_size)fail("string too large");u32(s.size());b+=s;}
    void strings(const vector<string>& a){u32(a.size());for(auto& x:a)str(x);}
    void value(const V& v){
        if(!v){byte(0);return;}
        switch(v->type_id){
        case LVSId::Void:byte(1);break;case LVSId::Unset:byte(2);break;
        case LVSId::Bool:byte(v->b()?4:3);break;
        case LVSId::SmallInt:case LVSId::BigInt:byte(5);str(asint(v).str());break;
        case LVSId::Float:byte(6);u64(std::bit_cast<uint64_t>(v->d()));break;
        case LVSId::String:byte(7);str(v->sread());break;
        default:fail("unsupported constant");
        }
    }
    void code(const P& p,unsigned depth=0){
        if(depth>256)fail("nesting limit");byte(bool(p));if(!p)return;
        u32(p->ins.size());
        for(auto& i:p->ins){
            byte(unsigned(i.op));str(i.t);str(i.u);u32(i.count);u32(i.target);u32(i.line);
            value(i.constant);strings(i.names);strings(i.sources);
            u32(i.blocks.size());for(auto& x:i.blocks)code(x,depth+1);
            byte(bool(i.fn));if(i.fn){auto& f=*i.fn;str(f.name);str(f.module);str(f.ret);byte(f.cls);
                u32(f.params.size());for(auto& a:f.params){str(a.name);strings(a.types);code(a.fallback,depth+1);}
                code(f.body,depth+1);
            }
            byte(bool(i.site));if(i.site){auto& c=*i.site;byte(c.kind);str(c.name);str(c.receiver_name);byte(c.direct_attr);code(c.receiver,depth+1);
                u32(c.args.size());for(auto& a:c.args){str(a.name);str(a.variable);strings(a.types);byte(a.named);byte(a.void_literal);byte(a.callback_reference);
                    code(a.code,depth+1);code(a.callback_name,depth+1);code(a.callback_args,depth+1);code(a.callback_receiver,depth+1);}
            }
        }
    }
};
struct Reader {
    string_view b; size_t pos=0, budget=max_items;shared_ptr<NameTable> symbols=make_shared<NameTable>();
    unsigned byte(){if(pos>=b.size())fail("truncated file");return static_cast<unsigned char>(b[pos++]);}
    bool flag(){auto n=byte();if(n>1)fail("invalid flag");return n!=0;}
    uint32_t u32(){uint32_t n=0;for(int j=0;j<4;++j)n|=uint32_t(byte())<<(8*j);return n;}
    uint64_t u64(){uint64_t n=0;for(int j=0;j<8;++j)n|=uint64_t(byte())<<(8*j);return n;}
    size_t items(){auto n=u32();if(n>budget||n>b.size()-pos)fail("section exceeds limit");budget-=n;return n;}
    string str(){auto n=u32();if(n>max_string||n>b.size()-pos)fail("invalid string length");auto s=string(b.substr(pos,n));pos+=n;return s;}
    vector<string> strings(){vector<string>a;auto n=items();a.reserve(min(n,size_t(4096)));for(size_t j=0;j<n;++j)a.push_back(str());return a;}
    V value(){
        switch(byte()){
        case 0:return {};case 1:return val();case 2:return val("unset");
        case 3:return make_lumino_bool(false);case 4:return make_lumino_bool(true);
        case 5:{auto s=str();if(s.size()>65536)fail("integer literal too large");return integer(parseint(s));}
        case 6:return num(std::bit_cast<double>(u64()));case 7:return text(str());
        default:fail("invalid constant tag");
        }
    }
    P code(unsigned depth=0){
        if(depth>256)fail("nesting limit");if(!flag())return {};
        auto p=program();p->symbols=symbols;auto n=items();p->ins.reserve(min(n,size_t(4096)));
        for(size_t j=0;j<n;++j){
            auto op=byte();if(op>unsigned(Op::ImportDefault)||op==unsigned(Op::LoadLocal))fail("invalid opcode");
            auto t=str();auto& i=emit(p,Op(op),std::move(t));i.u=str();i.count=u32();i.target=u32();
            auto line=u32();if(line>INT_MAX||i.count>max_items)fail("invalid instruction field");i.line=int(line);
            if(i.op==Op::CompoundName||i.op==Op::CompoundAttrName)i.scalar=scalar_op(i.u);
            i.constant=value();i.names=strings();i.sources=strings();
            auto nb=items();for(size_t k=0;k<nb;++k)i.blocks.push_back(code(depth+1));
            if(flag()){
                auto f=make_shared<Function>();f->name=str();f->module=str();f->ret=str();f->cls=flag();
                auto np=items();for(size_t k=0;k<np;++k){auto name=str();auto types=strings();f->params.push_back({std::move(name),std::move(types),code(depth+1)});}
                f->body=code(depth+1);i.fn=std::move(f);
            }
            if(flag()){
                auto c=make_shared<CallSite>();auto kind=byte();if(kind>CallSite::SelectCall)fail("invalid call kind");
                c->kind=CallSite::Kind(kind);c->name=str();c->receiver_name=str();c->direct_attr=flag();c->receiver=code(depth+1);
                auto na=items();for(size_t k=0;k<na;++k){Argument a;a.name=str();a.variable=str();a.types=strings();a.named=flag();a.void_literal=flag();a.callback_reference=flag();
                    a.code=code(depth+1);a.callback_name=code(depth+1);a.callback_args=code(depth+1);a.callback_receiver=code(depth+1);c->args.push_back(std::move(a));}
                i.site=std::move(c);
            }
        }
        return p;
    }
};
#include "lmc_compact.hpp"
// Check structured child roles and stack effects before *any* execution.
// Canonical compiler jumps are forward only; loops are structured opcodes.
inline void validate(const P& p,int initial=0,int result=0,unsigned depth=0){
    if(!p||depth>256)fail("missing/deep code");
    auto sub=[&](const P& b,int in=0,int out=0){validate(b,in,out,depth+1);};
    auto expr=[&](const P& b){sub(b,0,1);};
    vector<int> heights(p->ins.size()+1,-1);heights[0]=initial;
    auto edge=[&](size_t pc,int h){if(pc>p->ins.size())fail("jump outside code");if(heights[pc]!=-1&&heights[pc]!=h)fail("inconsistent stack at join");heights[pc]=h;};
    using O=Op;
    for(size_t pc=0;pc<p->ins.size();++pc){
        const auto& i=p->ins[pc];int pop=0,push=0;bool terminal=false,branch=false;
        auto require=[&](bool ok){if(!ok)fail("invalid "+string(opname(i.op))+" operands");};
        auto blocks=[&](size_t n){require(i.blocks.size()==n);};
        bool hasblocks=false;
        require(bool(i.constant)==(i.op==O::Const));
        require(bool(i.fn)==(i.op==O::Define||i.op==O::Closure));
        require(bool(i.site)==(i.op==O::Call||i.op==O::Select));
        if(i.fn){
            auto& f=*i.fn;require(!f.name.empty()&&!f.ret.empty()&&f.params.size()<=65535);
            if(f.cls)require(f.params.empty());
            if(i.op==O::Define)require(i.t==f.name);else require(!f.cls&&f.module.empty());
            for(auto& a:f.params){require(!a.name.empty()&&!a.types.empty());if(a.fallback)expr(a.fallback);}
            sub(f.body);
        }
        if(i.site){
            auto& c=*i.site;
            require((i.op==O::Select)==(c.kind==CallSite::SelectValue||c.kind==CallSite::SelectCall));
            if(c.kind==CallSite::Named)require(c.args.size()==2);
            if(c.kind==CallSite::Direct||c.kind==CallSite::Member)expr(c.receiver);else require(!c.receiver);
            for(auto& a:c.args){expr(a.code);require(bool(a.callback_name)==bool(a.callback_args));if(a.callback_name){expr(a.callback_name);expr(a.callback_args);}if(a.callback_receiver){require(bool(a.callback_name));expr(a.callback_receiver);}}
        }
        switch(i.op){
        case O::Const:case O::Load:case O::Closure:case O::Call:case O::Select:push=1;break;
        case O::Unary:case O::Truth:case O::GetAttr:case O::ArgPack:pop=1;push=1;break;
        case O::Binary:case O::GetIndex:case O::CallNamed:pop=2;push=1;break;
        case O::Slice:require(i.count<=3);pop=3;push=1;break;
        case O::Dict:require(i.count%2==0);[[fallthrough]];
        case O::Format:case O::List:case O::Tuple:case O::Set:case O::CallNamedDirect:pop=int(i.count);push=1;break;
        case O::Jump:case O::JumpFalse:case O::JumpTrue:require(i.target>pc&&i.target<=p->ins.size());branch=true;break;
        case O::Pop:case O::Store:case O::CompoundName:case O::Declare:pop=1;break;
        case O::CompoundAttrName:require(i.names.size()==1);pop=1;break;
        case O::SetIndex:pop=3;break;case O::SetAttr:pop=2;break;
        case O::Multi:hasblocks=true;pop=int(i.count);
            if(i.t.empty()){blocks(i.count);for(auto& b:i.blocks)sub(b,1,0);}
            else{require(i.count==1);blocks(2);expr(i.blocks[0]);sub(i.blocks[1],1,0);}break;
        case O::Define:hasblocks=true;require(i.blocks.size()<=(i.fn->cls?1u:0u));for(auto& b:i.blocks)expr(b);break;
        case O::Import:case O::Enum:case O::Nop:break;
        case O::ImportDefault:require(!i.t.empty()&&(i.t==i.u||i.u=="."+i.t)&&(isalpha((unsigned char)i.t[0])||i.t[0]=='_')&&all_of(i.t.begin(),i.t.end(),[](unsigned char c){return isalnum(c)||c=='_';}));break;
        case O::LoadMembers:require(i.sources.empty()||i.sources.size()==i.names.size());break;
        case O::IfBlock:case O::Switch:hasblocks=true;require(!i.blocks.empty()&&i.blocks.size()%2==0);
            for(size_t j=0;j<i.blocks.size();j+=2){if(i.blocks[j])expr(i.blocks[j]);else require(j+2==i.blocks.size());sub(i.blocks[j+1]);}
            if(i.op==O::Switch)pop=1;break;
        case O::While:case O::Each:hasblocks=true;blocks(2);expr(i.blocks[0]);sub(i.blocks[1]);break;
        case O::For:hasblocks=true;blocks(4);sub(i.blocks[0]);expr(i.blocks[1]);sub(i.blocks[2]);sub(i.blocks[3]);break;
        case O::Try:hasblocks=true;require(i.count<=1);blocks(1+i.names.size()+i.count);for(auto& b:i.blocks)sub(b);break;
        case O::WebBlock:hasblocks=true;blocks(1);sub(i.blocks[0]);pop=1;break;
        case O::Signal:require(i.count<=1&&has({"return","break","continue"},i.t));pop=int(i.count);terminal=true;break;
        case O::Special:require(has({"assert","raise","exit"},i.t));pop=int(i.count);break;
        case O::LoadLocal:fail("local-only opcode");
        }
        if(!hasblocks)blocks(0);
        if(heights[pc]<0)continue; // validate shapes even for unreachable code.
        auto h=heights[pc];require(h>=pop);h=h-pop+push;
        if(h>65536)fail("operand stack limit");
        if(branch){if(i.op!=O::Jump)require(h>=1);edge(i.target,h);if(i.op==O::Jump)continue;}
        if(!terminal)edge(pc+1,h);else require(h==0);
    }
    if(heights.back()!=-1&&heights.back()!=result)fail("invalid result stack");
}
#include "lmc_lift.hpp"
inline void rebuild_plans(const P& p,Compiler& c,bool restore){
    if(!p)return;
    for(auto& i:p->ins){
        for(auto& block:i.blocks)rebuild_plans(block,c,restore);
        if(i.site){rebuild_plans(i.site->receiver,c,restore);for(auto& a:i.site->args){rebuild_plans(a.code,c,restore);rebuild_plans(a.callback_name,c,restore);rebuild_plans(a.callback_args,c,restore);rebuild_plans(a.callback_receiver,c,restore);}}
        if(i.fn){for(auto& a:i.fn->params)rebuild_plans(a.fallback,c,restore);rebuild_plans(i.fn->body,c,restore);c.fast_function(i.fn);if(i.op==Op::Define)c.virtual_function(i.fn);}
        if(restore)restore_typed(i);
    }
}
inline string encode(const P& p,uint32_t format=version){
    validate(p);string payload;
    if(format==1){Writer w;w.code(p);payload=std::move(w.b);}
    else if(format==2)payload=CompactWriter().finish(p);
    else fail("unsupported format version");
    Writer h;h.b.assign(magic,8);h.u32(format);h.u32(lumino_legacy_syntax()?1:0);h.u32(payload.size());h.u32(checksum(payload));
    h.b.reserve(h.b.size()+payload.size());h.b+=payload;return std::move(h.b);
}
inline P decode(const string& bytes,uint32_t* actual=nullptr,bool prepare=true,bool internal_link=false){
    if(bytes.size()<24||bytes.size()>max_size+24||bytes.compare(0,8,magic,8))fail("invalid magic or file size");
    Reader header{bytes};header.pos=8;auto format=header.u32();
    if(format!=1&&format!=2)fail("unsupported format version");
    auto syntax=header.u32();if(syntax>1||(!internal_link&&syntax!=(lumino_legacy_syntax()?1u:0u)))fail("syntax mode mismatch");
    auto len=header.u32(),crc=header.u32();if(len!=bytes.size()-24)fail("invalid payload length");
    auto payload=string_view(bytes).substr(24);if(checksum(payload)!=crc)fail("checksum mismatch");
    P p;shared_ptr<NameTable> symbols;
    if(format==1){Reader r{payload};p=r.code();if(r.pos!=payload.size())fail("trailing bytes");symbols=r.symbols;}
    else{CompactReader r{payload};r.pools();p=r.code();if(r.pos!=payload.size())fail("trailing bytes");symbols=r.symbols;}
    validate(p);if(actual)*actual=format;
    if(prepare){Compiler compiler;compiler.symbols=symbols;rebuild_plans(p,compiler,lumino_vm::enabled());}
    return p;
}
inline P load(const fs::path& path,uint32_t* actual=nullptr,bool prepare=true,bool internal_link=false){
    std::ifstream f(path,std::ios::binary|std::ios::ate);if(!f)fail("cannot open file");
    auto n=f.tellg();if(n<0||n>std::streamoff(max_size+24))fail("file too large");
    string b(size_t(n),'\0');f.seekg(0);if(!f.read(b.data(),std::streamsize(b.size())))fail("cannot read file");
    return decode(b,actual,prepare,internal_link);
}
// The compiler records the first instruction of each top-level statement.
// Split only at those boundaries and revalidate each block, including jumps.
inline vector<P> statements(const P& p){
    vector<P> result;
    for(size_t start=0;start<p->ins.size();){
        if(!p->ins[start].line)fail("missing module statement boundary");
        auto end=start+1;while(end<p->ins.size()&&!p->ins[end].line)++end;
        auto q=program();q->symbols=p->symbols;
        for(size_t j=start;j<end;++j){auto i=p->ins[j];
            if(i.op==Op::Jump||i.op==Op::JumpFalse||i.op==Op::JumpTrue){if(i.target<start||i.target>end)fail("module jump crosses statement");i.target-=start;}
            q->ins.push_back(std::move(i));
        }
        validate(q);result.push_back(std::move(q));start=end;
    }
    return result;
}
inline void save(const fs::path& path,const P& p,uint32_t format=version){
    auto b=encode(p,format); // Also verify the actual emitted bytes before writing.
    (void)decode(b,nullptr,false);
    if(fs::exists(path))fail("output already exists (remove it or choose another name)");
    std::ofstream f(path,std::ios::binary);if(!f)fail("cannot create output");
    f.write(b.data(),std::streamsize(b.size()));f.close();
    if(!f){std::error_code ec;fs::remove(path,ec);fail("cannot write output");}
}
}
