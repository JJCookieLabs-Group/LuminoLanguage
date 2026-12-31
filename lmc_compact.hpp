// Included by lmc.hpp inside namespace lmc. LMC2 payload only.
struct CompactBytes {
    string b;
    void byte(unsigned x){if(b.size()>=max_size)fail("file too large");b.push_back(char(x));}
    void var(uint64_t x){while(x>=128){byte(unsigned(x&127)|128);x>>=7;}byte(unsigned(x));}
    void fixed64(uint64_t x){for(unsigned j=0;j<8;++j)byte(unsigned(x>>(j*8)));}
    void raw(string_view s){if(s.size()>max_size-b.size())fail("file too large");b.append(s);}
    void text_raw(string_view s){if(s.size()>max_string)fail("string too large");var(s.size());raw(s);}
};
struct CompactWriter {
    enum Field:uint32_t {T=1,U=2,Count=4,Target=8,Line=16,Constant=32,Names=64,Sources=128,Blocks=256,Fn=512,Site=1024};
    CompactBytes body;
    vector<string> strings_pool,constants_pool;
    unordered_map<string,size_t> strings_ids,constants_ids;
    size_t intern(const string& s){
        if(s.empty())return 0;
        auto [it,new_]=strings_ids.emplace(s,strings_pool.size()+1);
        if(new_)strings_pool.push_back(s);return it->second;
    }
    void str(const string& s){body.var(intern(s));}
    void strings(const vector<string>& a){body.var(a.size());for(auto& x:a)str(x);}
    size_t constant_id(const V& v){
        CompactBytes c;
        switch(v->type_id){
        case LVSId::Void:c.byte(1);break;case LVSId::Unset:c.byte(2);break;
        case LVSId::Bool:c.byte(v->b()?4:3);break;
        case LVSId::SmallInt:{c.byte(5);auto x=v->small_value();uint64_t u=static_cast<uint64_t>(x);c.var((u<<1)^(uint64_t(0)-uint64_t(x<0)));break;}
        case LVSId::BigInt:{c.byte(6);auto x=asint(v);c.byte(x<0);if(x<0)x=-x;vector<unsigned char> data;boost::multiprecision::export_bits(x,back_inserter(data),8,false);if(data.size()>32768)fail("integer literal too large");c.var(data.size());c.raw(string_view(reinterpret_cast<const char*>(data.data()),data.size()));break;}
        case LVSId::Float:c.byte(7);c.fixed64(std::bit_cast<uint64_t>(v->d()));break;
        case LVSId::String:c.byte(8);c.var(intern(v->sread()));break;
        default:fail("unsupported constant");
        }
        auto [it,new_]=constants_ids.emplace(c.b,constants_pool.size());
        if(new_)constants_pool.push_back(std::move(c.b));return it->second;
    }
    void instruction(const Instruction& i,unsigned depth){
            body.byte(unsigned(i.op));
            auto mask=uint32_t((i.t.empty()?0:T)|(i.u.empty()?0:U)|(i.count?Count:0)|(i.target?Target:0)|(i.line?Line:0)|(i.constant?Constant:0)|(i.names.empty()?0:Names)|(i.sources.empty()?0:Sources)|(i.blocks.empty()?0:Blocks)|(i.fn?Fn:0)|(i.site?Site:0));
            body.var(mask);
            if(mask&T)str(i.t);if(mask&U)str(i.u);if(mask&Count)body.var(i.count);if(mask&Target)body.var(i.target);if(mask&Line)body.var(i.line);
            if(mask&Constant)body.var(constant_id(i.constant));
            if(mask&Names)strings(i.names);if(mask&Sources)strings(i.sources);
            if(mask&Blocks){body.var(i.blocks.size());for(auto& x:i.blocks)code(x,depth+1);}
            if(i.fn){auto& f=*i.fn;str(f.name);str(f.module);str(f.ret);body.byte(f.cls);
                body.var(f.params.size());for(auto& a:f.params){str(a.name);strings(a.types);code(a.fallback,depth+1);}code(f.body,depth+1);}
            if(i.site){auto& c=*i.site;body.byte(unsigned(c.kind)|(c.direct_attr?8:0));str(c.name);str(c.receiver_name);code(c.receiver,depth+1);body.var(c.args.size());
                for(auto& a:c.args){unsigned flags=(a.named?1:0)|(a.void_literal?2:0)|(a.callback_reference?4:0)|(a.variable.empty()?0:8)|(a.callback_name?16:0)|(a.callback_receiver?32:0);
                    body.byte(flags);if(a.named){str(a.name);strings(a.types);}if(flags&8)str(a.variable);code(a.code,depth+1);
                    if(flags&16){code(a.callback_name,depth+1);code(a.callback_args,depth+1);}if(flags&32)code(a.callback_receiver,depth+1);
                }
            }
    }
    void code(const P& p,unsigned depth=0){
        if(depth>256)fail("nesting limit");
        if(!p){body.var(0);return;}body.var(p->ins.size()+1);
        for(auto& i:p->ins)instruction(i,depth);
    }
    // Write each independently compiled source statement to the shared LMC2
    // body, rebasing only its root-level forward jumps.
    size_t top_count=0;
    void append_top(P p){
        if(p->ins.size()>max_items-top_count)fail("too many top-level instructions");
        for(auto& i:p->ins){
            if(i.op==Op::Jump||i.op==Op::JumpFalse||i.op==Op::JumpTrue)i.target+=top_count;
            instruction(i,0);
        }
        top_count+=p->ins.size();
    }
    string finish_top(){
        CompactBytes out;out.var(strings_pool.size());for(auto& s:strings_pool)out.text_raw(s);
        out.var(constants_pool.size());for(auto& c:constants_pool)out.raw(c);
        out.var(top_count+1);out.raw(body.b);return std::move(out.b);
    }
    string finish(const P& p){code(p);CompactBytes out;out.var(strings_pool.size());for(auto& s:strings_pool)out.text_raw(s);
        out.var(constants_pool.size());for(auto& c:constants_pool)out.raw(c);out.raw(body.b);return std::move(out.b);}
};
struct CompactReader {
    string_view b;size_t pos=0,budget=max_items;
    shared_ptr<NameTable> symbols=make_shared<NameTable>();
    vector<string> strings_pool{""};vector<V> constants_pool;
    bool mapped=false;vector<string_view> borrowed_strings;vector<size_t> constant_offsets;
    unsigned byte(){if(pos>=b.size())fail("truncated file");return static_cast<unsigned char>(b[pos++]);}
    uint64_t var(){uint64_t n=0;for(unsigned shift=0;shift<=63;shift+=7){auto v=byte();if(shift==63&&v>1)fail("varint overflow");n|=uint64_t(v&127)<<shift;if(!(v&128)){if(shift&&!(v&127))fail("noncanonical varint");return n;}}fail("varint overflow");}
    size_t bounded(uint64_t max){auto n=var();if(n>max)fail("field exceeds limit");return size_t(n);}
    size_t claim(size_t n){if(n>budget||n>b.size()-pos)fail("section exceeds limit");budget-=n;return n;}
    size_t items(){return claim(bounded(max_items));}
    string_view raw(size_t n){if(n>b.size()-pos)fail("truncated field");auto s=b.substr(pos,n);pos+=n;return s;}
    string str(){if(mapped)return string(borrowed_strings.at(bounded(borrowed_strings.size()-1)));return strings_pool.at(bounded(strings_pool.size()-1));}
    vector<string> strings(){vector<string>a;auto n=items();a.reserve(min(n,size_t(4096)));for(size_t j=0;j<n;++j)a.push_back(str());return a;}
    uint64_t fixed64(){uint64_t x=0;for(unsigned j=0;j<8;++j)x|=uint64_t(byte())<<(j*8);return x;}
    V constant(){
        switch(byte()){
        case 1:return val();case 2:return val("unset");case 3:return make_lumino_bool(false);case 4:return make_lumino_bool(true);
        case 5:{auto x=var();auto magnitude=int64_t(x>>1);return integer_small((x&1)?-magnitude-1:magnitude);}
        case 6:{auto sign=byte();if(sign>1)fail("invalid bigint sign");auto data=raw(bounded(32768));if(data.empty()||data.back()==0)fail("invalid bigint magnitude");cpp_int x;
            boost::multiprecision::import_bits(x,reinterpret_cast<const unsigned char*>(data.data()),reinterpret_cast<const unsigned char*>(data.data()+data.size()),8,false);if(sign)x=-x;return integer(x);}
        case 7:return num(std::bit_cast<double>(fixed64()));case 8:return text(str());default:fail("invalid constant tag");
        }
    }
    void skip_constant(){
        switch(byte()){
        case 1:case 2:case 3:case 4:return;
        case 5:var();return;
        case 6:{auto sign=byte();if(sign>1)fail("invalid bigint sign");auto data=raw(bounded(32768));if(data.empty()||data.back()==0)fail("invalid bigint magnitude");return;}
        case 7:raw(8);return;
        case 8:bounded(borrowed_strings.size()-1);return;
        default:fail("invalid constant tag");
        }
    }
    V pooled_constant(){
        if(mapped){
            if(constant_offsets.empty())fail("missing constants");auto index=bounded(constant_offsets.size()-1);
            auto saved=pos;pos=constant_offsets[index];auto v=constant();pos=saved;return v;
        }
        if(constants_pool.empty())fail("missing constants");return constants_pool.at(bounded(constants_pool.size()-1))->clone();
    }
    void pools(){
        auto ns=items();
        if(mapped){borrowed_strings.reserve(1+min(ns,size_t(4096)));borrowed_strings.push_back("");}else strings_pool.reserve(1+min(ns,size_t(4096)));
        for(size_t j=0;j<ns;++j){auto s=raw(bounded(max_string));if(s.empty())fail("empty pooled string");if(mapped)borrowed_strings.push_back(s);else strings_pool.emplace_back(s);}
        auto nc=items();
        if(mapped){constant_offsets.reserve(min(nc,size_t(4096)));for(size_t j=0;j<nc;++j){constant_offsets.push_back(pos);skip_constant();}}
        else{constants_pool.reserve(min(nc,size_t(4096)));for(size_t j=0;j<nc;++j)constants_pool.push_back(constant());}
    }
    void instruction(const P& p,unsigned depth){
        using W=CompactWriter;
            auto op=byte();if(op>unsigned(Op::ImportDefault)||op==unsigned(Op::LoadLocal))fail("invalid opcode");
            auto mask=bounded(2047);auto t=mask&W::T?str():string();auto& i=emit(p,Op(op),std::move(t));
            if(mask&W::U)i.u=str();if(mask&W::Count)i.count=bounded(max_items);if(mask&W::Target)i.target=bounded(max_items);if(mask&W::Line)i.line=int(bounded(INT_MAX));
            if(i.op==Op::CompoundName||i.op==Op::CompoundAttrName)i.scalar=scalar_op(i.u);
            if(mask&W::Constant)i.constant=pooled_constant();
            if(mask&W::Names)i.names=strings();if(mask&W::Sources)i.sources=strings();
            if(mask&W::Blocks){auto nb=items();for(size_t k=0;k<nb;++k)i.blocks.push_back(code(depth+1));}
            if(mask&W::Fn){auto f=make_shared<Function>();f->name=str();f->module=str();f->ret=str();auto cls=byte();if(cls>1)fail("invalid class flag");f->cls=cls;
                auto np=items();for(size_t k=0;k<np;++k){auto name=str();auto types=strings();f->params.push_back({std::move(name),std::move(types),code(depth+1)});}f->body=code(depth+1);i.fn=std::move(f);}
            if(mask&W::Site){auto c=make_shared<CallSite>();auto flags=byte();if((flags&~15u)||(flags&7)>CallSite::SelectCall)fail("invalid call kind");
                c->kind=CallSite::Kind(flags&7);c->direct_attr=flags&8;c->name=str();c->receiver_name=str();c->receiver=code(depth+1);auto na=items();
                for(size_t k=0;k<na;++k){Argument a;auto f=byte();if(f&~63u)fail("invalid argument flags");a.named=f&1;a.void_literal=f&2;a.callback_reference=f&4;
                    if(a.named){a.name=str();a.types=strings();}if(f&8)a.variable=str();a.code=code(depth+1);
                    if(f&16){a.callback_name=code(depth+1);a.callback_args=code(depth+1);}if(f&32)a.callback_receiver=code(depth+1);c->args.push_back(std::move(a));}
                i.site=std::move(c);}
    }
    bool next_has_line(){
        auto saved=pos;byte();auto mask=bounded(2047);pos=saved;
        return (mask&CompactWriter::Line)!=0;
    }
    P code(unsigned depth=0){
        if(depth>256)fail("nesting limit");auto size=bounded(max_items+1);if(!size)return {};auto n=claim(size-1);
        auto p=program();p->symbols=symbols;p->ins.reserve(min(n,size_t(4096)));
        for(size_t j=0;j<n;++j)instruction(p,depth);
        return p;
    }
};
