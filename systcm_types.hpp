#pragma once
#include <string_view>
// Fixed-width annotations use existing numerical boxes; conversions and every
// write to a typed binding are checked. Expressions promote to ordinary int/float.
namespace systcm_types {
struct Type { const char* name; unsigned bytes; bool sign; bool floating; };
inline constexpr Type types[]={{"int8",1,true,false},{"uint8",1,false,false},{"int16",2,true,false},{"uint16",2,false,false},{"int32",4,true,false},{"uint32",4,false,false},{"int64",8,true,false},{"uint64",8,false,false},{"float32",4,true,true},{"float64",8,true,true}};
inline const Type* parse(std::string_view s){if(s.empty()||s.back()<'0'||s.back()>'9')return nullptr;if(s.starts_with("systcm."))s.remove_prefix(7);for(const auto& t:types)if(s==t.name)return &t;return nullptr;}
inline const Type* pointer_type(std::string_view s){if(s.starts_with("systcm."))s.remove_prefix(7);if(!s.starts_with("ptr(")||!s.ends_with(')'))return nullptr;s.remove_prefix(4);s.remove_suffix(1);return parse(s);}
inline cpp_int lower(const Type& t){if(!t.sign)return 0;return -(cpp_int(1)<<(t.bytes*8-1));}
inline cpp_int upper(const Type& t){return (cpp_int(1)<<(t.bytes*8-(t.sign?1:0)))-1;}
inline Error overflow(const Type& t,const string& value){return Error("OverflowError: "+value+" exceeds the range of "+t.name);}
inline V convert(const Type& t,V v,bool wrap=false){
    if(t.floating){
        if(wrap)throw Error("systcm.wrap: integer type required");
        if(v->type_id==LVSId::SmallInt){auto x=v->small_value();return num(t.bytes==4?double(static_cast<float>(x)):static_cast<double>(x));}
        if(v->is_integer()){
            // Avoid double rounding when converting a BigInt directly to binary32.
            cpp_int n=v->i(),m=n<0?-n:n;unsigned precision=t.bytes==4?24:53,exponent=t.bytes==4?128:1024;
            if(m==0)return num(0.0);
            unsigned bits=boost::multiprecision::msb(m)+1;
            if(bits>exponent||(bits==exponent&&m>((cpp_int(1)<<exponent)-(cpp_int(1)<<(exponent-precision)))))throw overflow(t,n.str());
            unsigned shift=bits>precision?bits-precision:0;cpp_int q=m>>shift;
            if(shift){cpp_int remainder=m-(q<<shift),half=cpp_int(1)<<(shift-1);if(remainder>half||(remainder==half&&(q&1)!=0))++q;}
            double x=ldexp(q.convert_to<double>(),int(shift));return num(n<0?-x:x);
        }
        double x=real(v);if(t.bytes==4){if(isfinite(x)&&abs(x)>numeric_limits<float>::max())throw overflow(t,float_text(x));x=static_cast<float>(x);}return num(x);
    }
    if(!wrap&&v->type_id==LVSId::SmallInt){
        int64_t n=v->small_value();unsigned bits=t.bytes*8;
        if(t.sign){if(bits==64||(n>=-(int64_t(1)<<(bits-1))&&n<(int64_t(1)<<(bits-1))))return v;}
        else if(n>=0&&(bits==64||uint64_t(n)<(uint64_t(1)<<bits)))return v;
        throw overflow(t,to_string(n));
    }
    cpp_int n;
    if(v->is_integer())n=v->i();
    else if(v->type_id==LVSId::Float&&isfinite(v->d())&&trunc(v->d())==v->d())n=cpp_int(v->d());
    else throw Error(string("systcm.")+t.name+": expected integral number");
    if(wrap){cpp_int mod=cpp_int(1)<<(8*t.bytes);n%=mod;if(n<0)n+=mod;if(t.sign&&n>=mod/2)n-=mod;}
    else if(n<lower(t)||n>upper(t))throw overflow(t,n.str());
    return integer(n);
}
struct Descriptor: LVSNative {
    const Type* type;
    explicit Descriptor(const Type* t):type(t){fn_=[t](A a){if(a.size()!=1)throw Error(string("systcm.")+t->name+": incorrect number of arguments");return convert(*t,a[0]);};}
    V clone() const override{return make_shared<Descriptor>(type);}
};
inline const Type& descriptor(const V& v){if(v->type_id==LVSId::Native)if(auto p=dynamic_cast<const Descriptor*>(v.get()))return *p->type;throw Error("systcm: expected fixed-width type descriptor");}
struct PointerDescriptor:LVSNative {const Type* type;explicit PointerDescriptor(const Type* t):type(t){fn_=[](A)->V{throw Error("systcm: use alloc(type,count) to allocate a pointer");};}V clone()const override{return make_shared<PointerDescriptor>(type);}};
// A capability token. No native address or integer handle is available to Lumino.
struct PointerValue:LVSNative {
    const Type* type;const void* owner;long long handle;
    function<V(V)> read;function<void(V,V)> write;
    PointerValue(const Type* t,const void* o,long long h,function<V(V)> r,function<void(V,V)> w):type(t),owner(o),handle(h),read(std::move(r)),write(std::move(w)){fn_=[](A)->V{throw Error("systcm: pointer is not callable");};}
    V clone()const override{return make_shared<PointerValue>(*this);}
};
inline PointerValue* pointer(const V& v){return v->type_id==LVSId::Native?dynamic_cast<PointerValue*>(v.get()):nullptr;}
inline bool annotation(std::string_view s){return parse(s)||pointer_type(s);}
inline bool matches_pointer(const V& v,const Type* t){auto p=pointer(v);return p&&p->type==t;}
}
