#pragma once
#include <bit>
#include <cstring>
#include <mutex>
namespace systcm_memory {
constexpr size_t max_buffer=16*1024*1024;
constexpr size_t max_total=64*1024*1024;
constexpr size_t max_buffers=1024;
constexpr size_t max_transfer=1024*1024;
struct Pointer{long long id;size_t offset;bool typed=false;};
inline size_t size_arg(V v,const char* label,size_t max=max_buffer){
    if(v->type_id==LVSId::SmallInt){auto n=v->small_value();if(n<0||uint64_t(n)>max)throw Error(string("systcm: invalid ")+label);return size_t(n);}
    auto n=asint(v);if(n<0||n>max)throw Error(string("systcm: invalid ")+label);return n.convert_to<size_t>();
}
inline Pointer pointer(V v){
    if(v->is_integer())return {small(v),0};
    if(v->type_id!=LVSId::Tuple||clvs_collection_size(v)!=2)throw Error("systcm: expected buffer handle or pointer");
    auto a=clvs_sequence(v);return {small(a[0]),size_arg(a[1],"pointer offset")};
}
inline V ptr_value(Pointer p){return arr({integer(p.id),integer(p.offset)},"tuple");}
inline void count(const A&a,size_t n,const char* op){if(a.size()!=n)throw Error(string("systcm.")+op+": incorrect number of arguments");}
inline unsigned char byte(V v){return static_cast<unsigned char>(size_arg(v,"byte",255));}
class Pool {
    std::mutex lock;
    std::map<long long,std::vector<unsigned char>> blocks;
    std::set<long long> typed_blocks;
    long long next=1;size_t total=0;
    std::vector<unsigned char>& find(Pointer p,size_t n=0){
        auto it=blocks.find(p.id);if(it==blocks.end())throw Error("systcm: invalid or freed pointer");
        if(typed_blocks.count(p.id)!=size_t(p.typed))throw Error("systcm: incompatible pointer handle");
        auto& b=it->second;if(p.offset>b.size()||n>b.size()-p.offset)throw Error("systcm: out of bounds");
        return b;
    }
    long long fresh(){if(next==LLONG_MAX)throw Error("systcm: handle exhaustion");return next++;}
public:
    long long alloc_id(size_t n,bool typed=false){
        std::lock_guard g(lock);
        if(blocks.size()>=max_buffers||n>max_buffer||n>max_total-total)throw Error("systcm: native buffer budget exceeded");
        multitasks_impl::memory_preflight(n);auto id=fresh();blocks.emplace(id,std::vector<unsigned char>(n,0));
        try{if(typed)typed_blocks.insert(id);}catch(...){blocks.erase(id);throw;}total+=n;return id;
    }
    V alloc(size_t n){return integer(alloc_id(n));}
    long long resize_id(Pointer p,size_t n){
        std::lock_guard g(lock);if(p.offset)throw Error("systcm: realloc requires base pointer");
        auto& old=find(p);auto oldsize=old.size();
        if(n>max_buffer||n>max_total-(total-oldsize))throw Error("systcm: native buffer budget exceeded");
        multitasks_impl::memory_preflight(n);std::vector<unsigned char> data(n,0);std::copy_n(old.begin(),std::min(n,oldsize),data.begin());
        auto id=fresh();blocks.emplace(id,std::move(data));
        try{if(p.typed)typed_blocks.insert(id);}catch(...){blocks.erase(id);throw;}blocks.erase(p.id);typed_blocks.erase(p.id);total=total-oldsize+n;return id;
    }
    V resize(Pointer p,size_t n){return integer(resize_id(p,n));}
    void free(Pointer p){
        std::lock_guard g(lock);if(p.offset)throw Error("systcm: free requires base pointer");
        auto n=find(p).size();blocks.erase(p.id);typed_blocks.erase(p.id);total-=n;
    }
    size_t size(Pointer p){std::lock_guard g(lock);return find(p).size()-p.offset;}
    V add(Pointer p,V shift){
        std::lock_guard g(lock);auto& b=find(p);
        auto n=cpp_int(p.offset)+asint(shift);
        if(n<0||n>b.size())throw Error("systcm: pointer arithmetic out of bounds");
        return ptr_value({p.id,n.convert_to<size_t>()});
    }
    V diff(Pointer a,Pointer b){
        std::lock_guard g(lock);find(a);find(b);
        if(a.id!=b.id)throw Error("systcm: pointer subtraction requires same allocation");
        return integer(cpp_int(a.offset)-cpp_int(b.offset));
    }
    uint64_t load(Pointer p,unsigned n){
        std::lock_guard g(lock);auto& b=find(p,n);uint64_t x=0;
        for(unsigned i=0;i<n;++i)x|=uint64_t(b[p.offset+i])<<(8*i);return x;
    }
    void store(Pointer p,unsigned n,uint64_t x){
        std::lock_guard g(lock);auto& b=find(p,n);
        for(unsigned i=0;i<n;++i)b[p.offset+i]=static_cast<unsigned char>(x>>(8*i));
    }
    void fill(Pointer p,size_t n,unsigned char v){
        std::lock_guard g(lock);auto& b=find(p,n);if(n)std::fill_n(b.begin()+p.offset,n,v);
    }
    void copy(Pointer dst,Pointer src,size_t n){
        std::lock_guard g(lock);auto& a=find(dst,n);auto& b=find(src,n);if(n)std::memmove(a.data()+dst.offset,b.data()+src.offset,n);
    }
    std::vector<unsigned char> read(Pointer p,size_t n){
        std::lock_guard g(lock);auto& b=find(p,n);return {b.begin()+p.offset,b.begin()+p.offset+n};
    }
    void write(Pointer p,const std::vector<unsigned char>& data){
        std::lock_guard g(lock);auto& b=find(p,data.size());if(!data.empty())std::copy(data.begin(),data.end(),b.begin()+p.offset);
    }
    size_t strlen(Pointer p){
        std::lock_guard g(lock);auto& b=find(p);auto start=b.begin()+p.offset;
        auto end=std::find(start,b.end(),0);if(end==b.end())throw Error("systcm: no NUL terminator in buffer");
        return static_cast<size_t>(end-start);
    }
    std::string read_cstr(Pointer p){
        std::lock_guard g(lock);auto& b=find(p);auto start=b.begin()+p.offset;
        auto end=std::find(start,b.end(),0);if(end==b.end())throw Error("systcm: no NUL terminator in buffer");
        return std::string(start,end);
    }
    V stats(){
        std::lock_guard g(lock);auto d=val("dct");dictput(d,text("allocated"),integer(total));dictput(d,text("buffers"),integer(blocks.size()));dictput(d,text("limit"),integer(max_total));return d;
    }
};
inline uint64_t intbits(V v,unsigned width){
    if(v->type_id==LVSId::SmallInt){auto n=v->small_value();unsigned bits=width*8;
        if(bits==64)return uint64_t(n);
        uint64_t limit=uint64_t(1)<<bits;
        if(n< -int64_t(limit/2)||(n>=0&&uint64_t(n)>=limit))throw Error("systcm: integer does not fit memory width");
        return uint64_t(n)&(limit-1);
    }
    cpp_int n=asint(v),limit=cpp_int(1)<<(width*8);
    if(n<-(limit/2)||n>=limit)throw Error("systcm: integer does not fit memory width");
    if(n<0)n+=limit;return n.convert_to<uint64_t>();
}
inline V signed_value(uint64_t n,unsigned width,bool sign){
    if(sign&&(n&(uint64_t(1)<<(width*8-1)))){
        if(width==8)return integer_small(std::bit_cast<int64_t>(n));
        return integer_small(static_cast<int64_t>(n)-static_cast<int64_t>(uint64_t(1)<<(width*8)));
    }
    if(n<=uint64_t(INT64_MAX))return integer_small(static_cast<int64_t>(n));
    return integer(cpp_int(n));
}
inline std::vector<unsigned char> bytes(V v){
    if(v->type_id!=LVSId::Bytes&&v->type_id!=LVSId::List&&v->type_id!=LVSId::Tuple)throw Error("systcm: expected bytes or integer sequence");
    if(clvs_collection_size(v)>max_transfer)throw Error("systcm: byte transfer exceeds 1 MiB");
    if(auto packed=clvs_native_bytes(v))return *packed;
    std::vector<unsigned char> data;data.reserve(clvs_collection_size(v));
    for(auto& x:clvs_sequence(v))data.push_back(byte(x));return data;
}
inline size_t typed_size(const systcm_types::Type& type,V count){return size_arg(count,"typed element count",max_buffer/type.bytes)*type.bytes;}
inline Pointer typed_at(long long id,const systcm_types::Type& type,V index){
    // Multiplication is bounded before converting to the host size type.
    return {id,size_arg(index,"typed index",max_buffer/type.bytes)*type.bytes,true};
}
inline V typed_pointer(const shared_ptr<Pool>& mem,long long id,const systcm_types::Type* type){
    try{
    auto read=[mem,id,type](V index)->V{
        auto bits=mem->load(typed_at(id,*type,index),type->bytes);
        if(type->floating)return type->bytes==4?num(std::bit_cast<float>(static_cast<uint32_t>(bits))):num(std::bit_cast<double>(bits));
        return signed_value(bits,type->bytes,type->sign);
    };
    auto write=[mem,id,type](V index,V value){
        auto checked=systcm_types::convert(*type,value);uint64_t bits;
        if(type->floating)bits=type->bytes==4?std::bit_cast<uint32_t>(static_cast<float>(checked->d())):std::bit_cast<uint64_t>(checked->d());
        else bits=intbits(checked,type->bytes);
        mem->store(typed_at(id,*type,index),type->bytes,bits);
    };
    return make_shared<systcm_types::PointerValue>(type,mem.get(),id,std::move(read),std::move(write));
    }catch(...){mem->free({id,0,true});throw;}
}
inline systcm_types::PointerValue& owned_pointer(const shared_ptr<Pool>& mem,const V& v){
    auto p=systcm_types::pointer(v);if(!p||p->owner!=mem.get())throw Error("systcm: expected owned typed pointer");return *p;
}
inline void add_typed_functions(map<string,V>& f,const shared_ptr<Pool>& mem){
    using namespace systcm_types;
    for(const auto& type:types)f[type.name]=make_shared<Descriptor>(&type);
    f["ptr"]=native([](A a){count(a,1,"ptr");return make_shared<PointerDescriptor>(&descriptor(a[0]));});
    f["sizeof"]=native([](A a){count(a,1,"sizeof");return integer(descriptor(a[0]).bytes);});
    f["alignof"]=native([](A a){count(a,1,"alignof");return integer(descriptor(a[0]).bytes);});
    f["min"]=native([](A a){count(a,1,"min");auto& t=descriptor(a[0]);return t.floating?num(t.bytes==4?double(numeric_limits<float>::lowest()):numeric_limits<double>::lowest()):integer(lower(t));});
    f["max"]=native([](A a){count(a,1,"max");auto& t=descriptor(a[0]);return t.floating?num(t.bytes==4?double(numeric_limits<float>::max()):numeric_limits<double>::max()):integer(upper(t));});
    f["cast"]=native([](A a){count(a,2,"cast");return convert(descriptor(a[0]),a[1]);});
    f["wrap"]=native([](A a){count(a,2,"wrap");return convert(descriptor(a[0]),a[1],true);});
    f["alloc"]=native([mem](A a){if(a.size()==1)return mem->alloc(size_arg(a[0],"size"));count(a,2,"alloc");auto& t=descriptor(a[0]);return typed_pointer(mem,mem->alloc_id(typed_size(t,a[1]),true),&t);});
    f["reallocTyped"]=native([mem](A a){count(a,2,"reallocTyped");auto& p=owned_pointer(mem,a[0]);return typed_pointer(mem,mem->resize_id({p.handle,0,true},typed_size(*p.type,a[1])),p.type);});
    f["free"]=native([mem](A a){count(a,1,"free");if(systcm_types::pointer(a[0])){auto& p=owned_pointer(mem,a[0]);mem->free({p.handle,0,true});}else mem->free(systcm_memory::pointer(a[0]));return val();});
    f["memSize"]=native([mem](A a){count(a,1,"memSize");if(systcm_types::pointer(a[0])){auto& p=owned_pointer(mem,a[0]);return integer(mem->size({p.handle,0,true}));}return integer(mem->size(systcm_memory::pointer(a[0])));});
}
inline void add_functions(map<string,V>& f){
    auto mem=make_shared<Pool>();
    f["malloc"]=native([mem](A a){count(a,1,"malloc");return mem->alloc(size_arg(a[0],"size"));});
    f["alloc"]=f["malloc"];
    f["calloc"]=native([mem](A a){count(a,2,"calloc");auto n=size_arg(a[0],"count"),s=size_arg(a[1],"size");if(s&&n>max_buffer/s)throw Error("systcm: calloc overflow");return mem->alloc(n*s);});
    f["realloc"]=native([mem](A a){count(a,2,"realloc");return mem->resize(pointer(a[0]),size_arg(a[1],"size"));});
    f["free"]=native([mem](A a){count(a,1,"free");mem->free(pointer(a[0]));return val();});
    f["memSize"]=native([mem](A a){count(a,1,"memSize");return integer(mem->size(pointer(a[0])));});
    f["memStats"]=native([mem](A a){count(a,0,"memStats");return mem->stats();});
    f["ptrAdd"]=native([mem](A a){count(a,2,"ptrAdd");return mem->add(pointer(a[0]),a[1]);});
    f["ptrDiff"]=native([mem](A a){count(a,2,"ptrDiff");return mem->diff(pointer(a[0]),pointer(a[1]));});
    for(unsigned n:{1u,2u,4u,8u}){
        auto label=std::to_string(n*8);
        f["load"+label]=native([mem,n](A a){count(a,1,"load");return signed_value(mem->load(pointer(a[0]),n),n,false);});
        f["loadU"+label]=f["load"+label];
        f["loadI"+label]=native([mem,n](A a){count(a,1,"loadI");return signed_value(mem->load(pointer(a[0]),n),n,true);});
        f["store"+label]=native([mem,n](A a){count(a,2,"store");mem->store(pointer(a[0]),n,intbits(a[1],n));return val();});
    }
    f["loadF32"]=native([mem](A a){count(a,1,"loadF32");return num(std::bit_cast<float>(static_cast<uint32_t>(mem->load(pointer(a[0]),4))));});
    f["loadF64"]=native([mem](A a){count(a,1,"loadF64");return num(std::bit_cast<double>(mem->load(pointer(a[0]),8)));});
    f["storeF32"]=native([mem](A a){count(a,2,"storeF32");mem->store(pointer(a[0]),4,std::bit_cast<uint32_t>(static_cast<float>(real(a[1]))));return val();});
    f["storeF64"]=native([mem](A a){count(a,2,"storeF64");mem->store(pointer(a[0]),8,std::bit_cast<uint64_t>(real(a[1])));return val();});
    f["memcpy"]=native([mem](A a){count(a,3,"memcpy");mem->copy(pointer(a[0]),pointer(a[1]),size_arg(a[2],"count"));return a[0];});
    f["memmove"]=f["memcpy"];
    f["memset"]=native([mem](A a){count(a,3,"memset");mem->fill(pointer(a[0]),size_arg(a[2],"count"),byte(a[1]));return a[0];});
    f["readBytes"]=native([mem](A a){count(a,2,"readBytes");return packed_bytes(mem->read(pointer(a[0]),size_arg(a[1],"count",max_transfer)));});
    f["writeBytes"]=native([mem](A a){count(a,2,"writeBytes");mem->write(pointer(a[0]),bytes(a[1]));return val();});
    f["readString"]=native([mem](A a){count(a,2,"readString");auto b=mem->read(pointer(a[0]),size_arg(a[1],"size"));return text(std::string(b.begin(),b.end()));});
    f["writeString"]=native([mem](A a){count(a,2,"writeString");auto s=stringval(a[1]);if(s.size()>max_buffer)throw Error("systcm: string exceeds buffer limit");mem->write(pointer(a[0]),{s.begin(),s.end()});return val();});
    f["strlen"]=native([mem](A a){count(a,1,"strlen");return integer(mem->strlen(pointer(a[0])));});
    f["readCString"]=native([mem](A a){count(a,1,"readCString");return text(mem->read_cstr(pointer(a[0])));});
    f["writeCString"]=native([mem](A a){count(a,2,"writeCString");auto s=stringval(a[1]);if(s.size()>=max_buffer||s.find('\0')!=string::npos)throw Error("systcm: invalid C string");std::vector<unsigned char> b(s.begin(),s.end());b.push_back(0);mem->write(pointer(a[0]),b);return val();});
    add_typed_functions(f,mem);
}
}
