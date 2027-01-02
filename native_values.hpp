#pragma once
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <shellapi.h>
#include <winhttp.h>
#include <windows.h>
#endif
#include <boost/multiprecision/cpp_int.hpp>
#if !defined(_WIN32) || !defined(LUMINO_RUNTIME_ONLY)
#include <boost/asio.hpp>
#endif
#include <cstdlib>
#include <cerrno>
#include <charconv>
#ifndef _WIN32
#include <curl/curl.h>
#endif
#include "lpm_paths.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <climits>
#include <cstdint>
#include <ctime>
#include <limits>
#include <cctype>
#include <iterator>
#include <complex>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <random>
#include <regex>
#include <sys/stat.h>
#include <set>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <vector>
#include <variant>
#include <unordered_map>
#include <unordered_set>
using namespace std; using boost::multiprecision::cpp_int; namespace fs=std::filesystem;
struct Error:runtime_error{using runtime_error::runtime_error;}; struct Incomplete:Error{using Error::Error;};
#include "adaptive_profile_counts.hpp"
inline bool adaptive_low_memory_enabled=false;
struct Node; using N=shared_ptr<Node>; struct Node{string kind_,t,u; vector<N> children_; vector<string> names; int line=0;string& k(){return kind_;}vector<N>& a(){return children_;}};
N node(string k,string t="",vector<N> a={}){auto n=make_shared<Node>();adaptive_counts::add(adaptive_counts::nodes);n->k()=k;n->t=t;n->a()=move(a);return n;}
#include "native_lvs.hpp"
struct Value;struct Scope;using Val=Value;using V=shared_ptr<Value>;using S=shared_ptr<Scope>;using A=vector<V>;
#include "worker_memory_control.hpp"
#include "native_lvs_values.hpp"
#include "clvs_string_index.hpp"
cpp_int asint(V v){if(!v->is_integer())throw Error("expected int");return v->i();}
double real(V v){if(v->type_id==LVSId::Float)return v->d();if(v->type_id==LVSId::SmallInt)return static_cast<double>(v->small_value());if(v->type_id==LVSId::BigInt)return v->i().convert_to<double>();throw Error("expected number");}
long long small(V v){if(v->type_id==LVSId::SmallInt)return v->small_value();auto n=asint(v);if(n>LLONG_MAX||n<LLONG_MIN)throw Error("integer too large for index");return n.convert_to<long long>();}
string stringval(V v){if(v->type_id!=LVSId::String)throw Error("expected string");return v->sread();}
bool numeric(V v){return v->is_integer()||v->type_id==LVSId::Float;}
inline bool lvs_truth(const V& v){
    switch(v->type_id){
    case LVSId::Void:return false;case LVSId::Bool:return v->b();
    case LVSId::SmallInt:return v->small_value()!=0;case LVSId::BigInt:return v->i()!=0;
    case LVSId::Float:return v->d()!=0.0;case LVSId::String:return !v->sread().empty();
    case LVSId::List:case LVSId::Tuple:case LVSId::Set:case LVSId::Bytes:case LVSId::Dict:return clvs_collection_size(v)!=0;
    default:return true;
    }
}
bool truth(V v){return lvs_truth(v);}
// Parse valid subnormal numbers without std::stod's ERANGE rejection.
inline double parse_float(const string& s){
    char* end=nullptr;errno=0;double d=std::strtod(s.c_str(),&end);
    if(end==s.c_str()||end!=s.c_str()+s.size())throw Error("invalid float");
    if(errno==ERANGE&&std::isinf(d))throw Error("float out of range");
    return d;
}
inline void append_small_int(string& out,int64_t value){
    char buffer[32];auto r=std::to_chars(buffer,buffer+sizeof(buffer),value);
    if(r.ec!=std::errc{})throw Error("integer formatting failed");
    out.append(buffer,r.ptr);
}
inline string float_text(double d){
    char buffer[128];auto r=std::to_chars(buffer,buffer+sizeof(buffer),d,std::chars_format::general);
    if(r.ec!=std::errc{})throw Error("float formatting failed");
    string s(buffer,r.ptr);if(isfinite(d)&&s.find_first_of(".eE")==string::npos)s+=".0";return s;
}
#include "systcm_types.hpp"
// Correctly round an integer ratio directly to binary64, including subnormals.
inline double integer_ratio(cpp_int x,cpp_int y){
    if(y==0)throw Error("ZeroDivisionError: division by zero");
    bool negative=(x<0)!=(y<0);if(x<0)x=-x;if(y<0)y=-y;
    auto sign=[&](double v){return negative?-v:v;};
    if(x==0)return sign(0.0);
    long long e=static_cast<long long>(boost::multiprecision::msb(x))-static_cast<long long>(boost::multiprecision::msb(y));
    if(e>1024)return sign(INFINITY);if(e< -1075)return sign(0.0);
    if(e>=0){if(x<(y<<static_cast<unsigned>(e)))--e;}
    else if((x<<static_cast<unsigned>(-e))<y)--e;
    if(e>1023)return sign(INFINITY);if(e< -1075)return sign(0.0);
    int scale=static_cast<int>(max(-1074LL,e-52));
    if(scale<0)x<<=static_cast<unsigned>(-scale);else y<<=static_cast<unsigned>(scale);
    cpp_int q=x/y,r=x%y;auto twice=r<<1;
    if(twice>y||(twice==y&&(q&1)!=0))++q;
    return sign(std::ldexp(q.convert_to<double>(),scale));
}
inline double exact_division(const V& a,const V& b){
    // cpp_int conversion before division avoids inf/inf and premature overflow.
    auto exact_input=[](const V& v){return !v->is_integer()||(v->type_id==LVSId::SmallInt&&v->small_value()>=-9007199254740992LL&&v->small_value()<=9007199254740992LL);};
    if(exact_input(a)&&exact_input(b)){double x=real(a),y=real(b);if(y==0)throw Error("ZeroDivisionError: division by zero");return x/y;}
    if((a->is_integer()||b->is_integer())&&numeric(a)&&numeric(b)&&
       (a->is_integer()||std::isfinite(a->d()))&&(b->is_integer()||std::isfinite(b->d()))){
        // Preserve the sign of a floating zero (cpp_int cannot represent -0).
        if(!a->is_integer()&&a->d()==0.0){
            if(b->is_integer()&&b->i()==0)throw Error("ZeroDivisionError: division by zero");
            return std::copysign(0.0,std::signbit(a->d())!=(b->i()<0)?-1.0:1.0);
        }
        auto parts=[](const V& v)->pair<cpp_int,int>{
            if(v->is_integer())return {v->i(),0};
            int exponent=0;double m=std::frexp(v->d(),&exponent);
            return {cpp_int(std::ldexp(m,53)),exponent-53};
        };
        auto [x,xe]=parts(a);auto [y,ye]=parts(b);
        if(y==0)throw Error("ZeroDivisionError: division by zero");
        int shift=xe-ye;if(shift>0)x<<=static_cast<unsigned>(shift);else if(shift<0)y<<=static_cast<unsigned>(-shift);
        return integer_ratio(std::move(x),std::move(y));
    }
    double x=real(a),y=real(b);if(y==0)throw Error("ZeroDivisionError: division by zero");return x/y;
}
inline long long slice_bound(const V& v,long long len){
    if(v->type_id==LVSId::SmallInt){auto i=v->small_value();if(i<0){if(i< -len)return 0;i+=len;}return max(0LL,min(static_cast<long long>(i),len));}
    auto i=asint(v);if(i<0)i+=len;if(i<=0)return 0;if(i>=len)return len;return i.convert_to<long long>();
}
string show(V v,int depth=0){if(depth>12)return "...";if(v->type_id==LVSId::SmallInt){string r;append_small_int(r,v->small_value());return r;}if(v->k()=="int")return v->i().str();if(v->k()=="float"){return float_text(v->d());}if(v->k()=="bool")return v->b()?"TRUE":"FALSE";if(v->k()=="void")return "VOID";if(v->k()=="string"||v->k()=="enumval")return v->sread();if(v->k()=="complex"){ostringstream s;s<<v->z();return s.str();}if(auto p=clvs_native_bytes(v)){string r="[";for(auto x:*p){if(r.size()>1)r+=", ";append_small_int(r,x);}return r+"]";}if(v->k()=="lst"||v->k()=="set"||v->k()=="tuple"||v->k()=="bytes"||v->k()=="dct"){string r=v->k()=="dct"||v->k()=="set"?"{":v->k()=="tuple"?"(":"[";if(v->k()=="dct"){for(auto&x:v->dict()){if(r.size()>1)r+=", ";r+=show(x.first,depth+1)+": "+show(x.second,depth+1);}}else for(const auto&x:clvs_sequence(v)){if(r.size()>1)r+=", ";r+=show(x,depth+1);}return r+(v->k()=="dct"||v->k()=="set"?"}":v->k()=="tuple"?")":"]");}return "<"+v->k()+" "+v->label()+">";}
// NCV is a semantic tag, derived from the float payload (no SDK ABI change).
inline bool is_ncv(const V& v){return (v->type_id==LVSId::Float&&!std::isfinite(v->d()))||(v->type_id==LVSId::Complex&&(!std::isfinite(v->z().real())||!std::isfinite(v->z().imag())));}
inline void require_comparable(const V& v){if(is_ncv(v))throw Error("NCV comparing");}
inline int compare_int_float(const cpp_int& x,double f){
    if(!std::isfinite(f))throw Error("NCV comparing");
    double whole=std::trunc(f);
    cpp_int y(whole);
    if(x<y)return -1;
    if(x>y)return 1;
    return f>whole?-1:f<whole?1:0;
}
inline int compare_int_float(int64_t x,double f){
    if(!std::isfinite(f))throw Error("NCV comparing");
    if(f>=0x1p63)return -1;
    if(f< -0x1p63)return 1;
    int64_t y=static_cast<int64_t>(f);
    if(x<y)return -1;
    if(x>y)return 1;
    double whole=std::trunc(f);
    return f>whole?-1:f<whole?1:0;
}
inline int compare_int_float(const V& x,double f){
    return x->type_id==LVSId::SmallInt?compare_int_float(x->small_value(),f):compare_int_float(x->i(),f);
}
using ComparePair=pair<const Value*,const Value*>;
struct ComparePairLess{
    bool operator()(const ComparePair& a,const ComparePair& b)const{
        less<const Value*> lessptr;return a.first==b.first?lessptr(a.second,b.second):lessptr(a.first,b.first);
    }
};
using ComparedPairs=set<ComparePair,ComparePairLess>;
inline bool equal(V a,V b);
inline bool comparison_structural(const V& v){auto k=v->type_id;return k==LVSId::List||k==LVSId::Tuple||k==LVSId::Set||k==LVSId::Dict||k==LVSId::Bytes;}
// Type IDs are the common dispatch for scalar and graph equality.
inline bool equal_atom(const V& a,const V& b){
    auto x=a->type_id,y=b->type_id;
    if(a->is_integer()&&b->is_integer())
        return x==LVSId::SmallInt&&y==LVSId::SmallInt?a->small_value()==b->small_value():a->i()==b->i();
    if(x!=y){
        if(a->is_integer()&&y==LVSId::Float)return compare_int_float(a,b->d())==0;
        if(x==LVSId::Float&&b->is_integer())return compare_int_float(b,a->d())==0;
        return false;
    }
    switch(x){
    case LVSId::Void:return true;case LVSId::Float:return a->d()==b->d();
    case LVSId::Bool:return a->b()==b->b();case LVSId::String:return a->sread()==b->sread();
    case LVSId::Complex:return a->z()==b->z();default:return a==b;
    }
}
// Ordered values are compared using an explicit work list, not C++ recursion.
// Unordered key matching inherits the ancestor pairs and uses independent branches.
inline bool equal_graph(V a,V b,ComparedPairs seen,unsigned unordered_depth=0){
    if(unordered_depth>256)throw Error("comparison nesting limit exceeded");
    vector<pair<V,V>> todo;todo.emplace_back(std::move(a),std::move(b));
    while(!todo.empty()){
        auto [x,y]=std::move(todo.back());todo.pop_back();require_comparable(x);require_comparable(y);
        auto k=x->type_id;
        if(k!=y->type_id||!comparison_structural(x)){
            if(!equal_atom(x,y))return false;
            continue;
        }
        if(!seen.emplace(x.get(),y.get()).second)continue;
        if(k==LVSId::Bytes){
            if(auto a=clvs_native_bytes(x))if(auto b=clvs_native_bytes(y)){if(*a!=*b)return false;continue;}
        }
        if(k==LVSId::List||k==LVSId::Tuple||k==LVSId::Bytes){
            auto xv=clvs_sequence(x),yv=clvs_sequence(y);if(xv.size()!=yv.size())return false;
            for(size_t j=xv.size();j>0;--j)todo.emplace_back(xv[j-1],yv[j-1]);
        }else if(k==LVSId::Set){
            auto& xa=x->a();auto& ya=y->a();if(xa.size()!=ya.size())return false;
            if(x==y){for(auto& i:xa)todo.emplace_back(i,i);continue;}
            vector<bool> used(ya.size());
            for(auto& i:xa){bool found=false;for(size_t j=0;j<ya.size();++j)if(!used[j]&&(comparison_structural(i)||comparison_structural(ya[j])?equal_graph(i,ya[j],seen,unordered_depth+1):equal(i,ya[j]))){used[j]=true;found=true;break;}if(!found)return false;}
        }else{
            auto& xa=x->dict();auto& ya=y->dict();if(xa.size()!=ya.size())return false;
            if(x==y){for(auto& i:xa){todo.emplace_back(i.first,i.first);todo.emplace_back(i.second,i.second);}continue;}
            vector<bool> used(ya.size());
            for(auto& i:xa){bool found=false;for(size_t j=0;j<ya.size();++j)if(!used[j]&&(comparison_structural(i.first)||comparison_structural(ya[j].first)?equal_graph(i.first,ya[j].first,seen,unordered_depth+1):equal(i.first,ya[j].first))){used[j]=true;todo.emplace_back(i.second,ya[j].second);found=true;break;}if(!found)return false;}
        }
    }return true;
}
inline bool equal(V a,V b){
    require_comparable(a);require_comparable(b);
    if(a->type_id==b->type_id&&comparison_structural(a))return equal_graph(std::move(a),std::move(b),{});
    return equal_atom(a,b);
}
bool lessv(V a,V b){require_comparable(a);require_comparable(b);if(a->is_integer()&&b->is_integer()){if(a->type_id==LVSId::SmallInt&&b->type_id==LVSId::SmallInt)return a->small_value()<b->small_value();return a->i()<b->i();}if(numeric(a)&&numeric(b)){if(a->is_integer())return compare_int_float(a,b->d())<0;if(b->is_integer())return compare_int_float(b,a->d())>0;return a->d()<b->d();}if(a->type_id==LVSId::String&&b->type_id==LVSId::String)return a->sread()<b->sread();throw Error("incomparable types");}
A tupleargs(V v){if(v->k()!="tuple")throw Error("function arguments must be a tuple; use () or (value,)");return clvs_sequence(v).copy();}
inline size_t string_group_count(const string& s){
    if(s.empty())return 0;
    size_t count=1;
    for(size_t i=1;i<s.size();++i)count+=(static_cast<unsigned char>(s[i])&0xc0)!=0x80;
    return count;
}
// Snapshot structural dictionary keys at insertion and when exposing them.
 // Legacy mutable-key programs can opt out explicitly.
// Migration-only compatibility mode. Captured once before any worker starts.
inline bool lumino_legacy_syntax(){static const bool enabled=[](){auto e=std::getenv("LUMINO_LEGACY");return e&&string(e)=="1";}();return enabled;}
inline bool dict_snapshot_keys(){
    static const bool enabled=[](){auto e=std::getenv("LUMINO_MUTABLE_KEYS");return !e||string(e)!="1";}();
    return enabled;
}
inline bool structural_key(const V& v){return comparison_structural(v);}
struct KeySnapshot{
    unordered_map<const Value*,V> memo;set<const Value*> active;
    V copy(const V& v,size_t depth=0){
        require_comparable(v);
        if(!structural_key(v))return v;
        if(depth>=48)throw Error("Dictionary key nesting limit exceeded");
        if(active.count(v.get()))throw Error("Cyclic dictionary key");
        auto found=memo.find(v.get());if(found!=memo.end())return found->second;
        if(clvs_native_bytes(v)){auto out=v->clone();memo.emplace(v.get(),out);return out;}
        active.insert(v.get());V out;
        if(v->type_id==LVSId::Dict){
            out=val("dct");
            for(auto& item:v->dict()){
                auto k=copy(item.first,depth+1),x=copy(item.second,depth+1);
                out->dict().emplace_back(std::move(k),std::move(x));
            }
        }else{
            A items;auto view=clvs_sequence(v);items.reserve(view.size());
            for(auto& item:view)items.push_back(copy(item,depth+1));
            out=arr(std::move(items),v->k());
        }
        active.erase(v.get());memo.emplace(v.get(),out);return out;
    }
};
inline V snapshot_dict_key(const V& v){
    return dict_snapshot_keys()&&structural_key(v)?KeySnapshot().copy(v):v;
}
inline CLVSPackedIntTable* clvs_packed_dict(const V& v);
A iterable(V v){
    A a;
    switch(v->type_id){
    case LVSId::List:case LVSId::Set:case LVSId::Tuple:case LVSId::Bytes:return clvs_sequence(v).copy();
    case LVSId::Dict:
        if(auto p=clvs_packed_dict(v)){a.reserve(p->count());p->visit_ordered([&](int64_t key,int64_t){a.push_back(integer_small(key));});}
        else for(auto& x:v->dict())a.push_back(snapshot_dict_key(x.first));
        return a;
    case LVSId::String:{
        const auto& input=v->sread();
        for(size_t i=0;i<input.size();){size_t j=i+1;while(j<input.size()&&(static_cast<unsigned char>(input[j])&0xc0)==0x80)++j;a.push_back(text(input.substr(i,j-i)));i=j;}
        return a;
    }
    default:throw Error("not iterable");
    }
}
// Ordered vectors remain the canonical collection representation. Only stable
// scalar keys are indexed; mutable/composite keys retain the legacy scan.
// The old SDK exposes mutable references (including to scalar payloads).
// Disable host indexing for the rest of the process before loading a native DLL.
inline bool clvs_external_native=false;
// Four weak slots do not retain strings or change the native Value ABI.
// Internal in-place append changes byte length; native DLLs may mutate any byte.
struct CLVSStringIndexCache {
    struct Entry {weak_ptr<Value> owner; const char* data=nullptr; size_t bytes=0; CLVSStringIndex index;};
    Entry entries[4];
    size_t next=0;
};
inline thread_local CLVSStringIndexCache clvs_string_cache;
inline void clvs_clear_string_index_cache(){
    for(auto& e:clvs_string_cache.entries){e.index.reset();e.owner.reset();e.data=nullptr;e.bytes=0;}
    clvs_string_cache.next=0;
}
inline CLVSStringIndex& clvs_string_index(const V& v,CLVSStringIndex& local){
    const auto& str=v->sread();
    if(clvs_external_native||str.size()<=32||static_cast<const LVSString&>(*v).mutable_escaped())return local;
    for(auto& e:clvs_string_cache.entries){
        if(e.owner.expired()){e.index.reset();e.owner.reset();}
        else if(e.bytes==str.size()&&e.data==str.data()&&e.owner.lock()==v)return e.index;
    }
    auto& e=clvs_string_cache.entries[clvs_string_cache.next++%(adaptive_low_memory_enabled?1u:4u)];
    e.index.reset();e.owner=v;e.data=str.data();e.bytes=str.size();return e.index;
}
inline size_t clvs_string_length(const V& v){
    CLVSStringIndex local;
    return clvs_string_index(v,local).size(v->sread());
}

inline bool clvs_hash_enabled(){
    static const bool configured=[](){auto e=std::getenv("LUMINO_CLVS");return !e||string(e)!="0";}();
    return configured&&!clvs_external_native;
}
inline size_t clvs_integer_hash(const cpp_int& x){
    if(x>=INT64_MIN&&x<=INT64_MAX)return hash<int64_t>{}(x.convert_to<int64_t>());
    size_t h=x<0?0x91e10da5u:0x9e3779b9u;
    const auto& backend=x.backend();
    for(size_t i=0;i<backend.size();++i)
        h^=hash<uint64_t>{}(static_cast<uint64_t>(backend.limbs()[i]))+static_cast<size_t>(0x9e3779b97f4a7c15ULL)+(h<<6)+(h>>2);
    return h;
}
inline bool clvs_hash(const V& key,size_t& h){
    require_comparable(key);
    if(key->type_id==LVSId::SmallInt){h=hash<int64_t>{}(key->small_value());return true;}
    if(key->type_id==LVSId::BigInt){h=clvs_integer_hash(key->i());return true;}
    if(key->type_id==LVSId::Float){
        double f=key->d();
        if(std::trunc(f)==f){
            h=f>=-0x1p63&&f<0x1p63?hash<int64_t>{}(static_cast<int64_t>(f)):clvs_integer_hash(cpp_int(f));
        }else h=hash<double>{}(f);
        return true;
    }
    switch(key->type_id){
    case LVSId::String:h=hash<string>{}(key->sread());return true;
    case LVSId::Bool:h=key->b()?1:0;return true;
    case LVSId::Void:h=2;return true;
    default:return false;
    }
}
inline constexpr size_t clvs_missing=static_cast<size_t>(-1);
// Flat scalar snapshots can remain shared for length, index and membership
// reads; raw mutable vector references materialize local Value wrappers.
inline size_t clvs_flat_find(const V& v,const CLVSFlatPayload& data,const V& key){
    size_t step=v->type_id==LVSId::Dict?2:1,hash_value=0;
    if(data.indexed&&clvs_hash(key,hash_value)){
        size_t best=clvs_missing;
        auto range=data.index.equal_range(hash_value);
        for(auto it=range.first;it!=range.second;++it){
            auto pos=it->second;
            if(pos<best&&equal(data.atoms[pos*step].thaw(),key))best=pos;
        }
        return best;
    }
    for(size_t i=0;i<data.atoms.size();i+=step)if(equal(data.atoms[i].thaw(),key))return i/step;
    return clvs_missing;
}
inline V clvs_flat_snapshot(const V& v){
    if(!clvs_hash_enabled())return {};
    auto flat=clvs_flat_storage(v);
    if(!flat||clvs_native_list(v)||clvs_scalar_list(v)||clvs_native_table(v))return {};
    shared_ptr<const CLVSFlatPayload> payload=flat->backing;
    if(!flat->frozen){
        // Access raw source arrays without invalidating the cache. DataCopy
        // is called only with the source interpreter exclusively owning its
        // Value wrappers. Native extensions, which can retain references,
        // are incompatible with multitasks.
        const bool dict=v->type_id==LVSId::Dict;
        const A* items=nullptr;const LVSDictEntries* entries=nullptr;
        if(dict)entries=&static_cast<const LVSDict&>(*v).dict_;
        else if(v->type_id==LVSId::List)items=&static_cast<const LVSList&>(*v).a_;
        else items=&static_cast<const LVSSet&>(*v).a_;
        size_t n=dict?entries->size():items->size();
        if(n<32)return {};
        // Identity can matter elsewhere in the graph: if any scalar has a
        // second owner, fall back to DataCopy's normal memoized graph copy.
        if(dict){
            for(const auto& e:*entries)if(!CLVSFlatAtom::eligible(e.first)||!CLVSFlatAtom::eligible(e.second))return {};
        }else for(const auto& item:*items)if(!CLVSFlatAtom::eligible(item))return {};
        // A legacy caller may retain a reference to a vector or scalar
        // after its accessor returns. Validate the cached scalar values
        // against the source rather than relying solely on invalidation.
        if(payload){
            bool same=payload->atoms.size()==n*(dict?2:1);
            if(dict){for(size_t i=0;same&&i<n;++i){auto& e=(*entries)[i];same=payload->atoms[2*i].matches(e.first)&&payload->atoms[2*i+1].matches(e.second);}}
            else for(size_t i=0;same&&i<n;++i)same=payload->atoms[i].matches((*items)[i]);
            if(!same)payload.reset();
        }
        if(!payload){
            auto data=make_shared<CLVSFlatPayload>();
            data->atoms.reserve(n*(dict?2:1));
            data->indexed=dict||v->type_id==LVSId::Set;
            if(data->indexed)data->index.reserve(n);
            auto add_key=[&](const V& key,size_t pos){
                if(data->indexed){
                    size_t h;
                    if(clvs_hash(key,h))data->index.emplace(h,pos);
                    else{data->indexed=false;data->index.clear();}
                }
                data->atoms.push_back(CLVSFlatAtom::freeze(key));
            };
            if(dict)for(size_t i=0;i<n;++i){auto& e=(*entries)[i];add_key(e.first,i);data->atoms.push_back(CLVSFlatAtom::freeze(e.second));}
            else if(v->type_id==LVSId::Set)for(size_t i=0;i<n;++i)add_key((*items)[i],i);
            else for(const auto& item:*items)data->atoms.push_back(CLVSFlatAtom::freeze(item));
            payload=data;flat->backing=payload;
        }
    }
    V result;
    if(v->type_id==LVSId::List){
        if(auto p=dynamic_cast<const LVSTypedList*>(v.get()))result=gc_make<LVSTypedList>(p->element_type);
        else result=gc_make<LVSList>();
    }else if(v->type_id==LVSId::Set){
        if(auto p=dynamic_cast<const LVSTypedSet*>(v.get()))result=gc_make<LVSTypedSet>(p->element_type);
        else result=gc_make<LVSIndexedSet>();
    }else result=gc_make<LVSIndexedDict>();
    auto local=clvs_flat_storage(result);local->backing=std::move(payload);local->frozen=true;
    return result;
}
inline bool clvs_small_values(const V& v,vector<int64_t>& out){
    if(!clvs_hash_enabled())return false;
    if(v->type_id==LVSId::List)if(auto p=clvs_native_list(v)){out=p->native_values.copy_ints();return true;}
    if(v->type_id==LVSId::Tuple)if(auto p=clvs_native_tuple(v)){out=p->copy_ints();return true;}
    auto items=clvs_sequence(v);out.reserve(items.size());for(const auto& item:items){if(item->type_id!=LVSId::SmallInt)return false;out.push_back(item->small_value());}return true;
}
inline V clvs_runtime_sequence(A items,string kind){
    if(clvs_hash_enabled()&&(kind=="lst"||kind=="tuple")){
        vector<int64_t> native;native.reserve(items.size());bool ok=true;
        for(auto& item:items){if(item->type_id!=LVSId::SmallInt){ok=false;break;}native.push_back(item->small_value());}
        if(ok){if(kind=="lst")return gc_make<LVSCompactIntList>(std::move(native));return gc_make<LVSCompactIntTuple>(native);}
    }return arr(std::move(items),kind);
}
template<class KeyAt,class Match>
size_t clvs_find_raw(CLVSHashIndex* cache,size_t n,KeyAt key_at,bool hashable,size_t h,Match matches){
    if(cache&&clvs_hash_enabled()&&hashable){
        if(!cache->valid||cache->size!=n){
            cache->valid=false;cache->scalar_only=true;cache->reset(n);
            for(size_t i=0;i<n;++i){size_t kh;if(!clvs_hash(key_at(i),kh)){cache->scalar_only=false;cache->flat.clear();break;}cache->add_slot(kh,i);}
            cache->size=n;cache->valid=true;
        }
        if(cache->scalar_only)return cache->find(h,[&](size_t i){return matches(key_at(i));});
    }
    for(size_t i=0;i<n;++i)if(matches(key_at(i)))return i;
    return clvs_missing;
}
template<class KeyAt>
size_t clvs_find(CLVSHashIndex* cache,size_t n,KeyAt key_at,const V& key){size_t h=0;bool hashable=clvs_hash(key,h);return clvs_find_raw(cache,n,key_at,hashable,h,[&](const V& k){return equal(k,key);});}
inline bool clvs_equal_small(const V& v,int64_t key){
    if(v->type_id==LVSId::SmallInt)return v->small_value()==key;
    if(v->type_id==LVSId::BigInt)return v->i()==key;
    return v->type_id==LVSId::Float&&compare_int_float(key,v->d())==0;
}
inline void clvs_append_index(CLVSHashIndex* cache,size_t position,const V& key){
    if(!cache||!cache->valid||!clvs_hash_enabled())return;
    if(cache->size!=position){cache->invalidate();return;}
    size_t h;
    if(cache->scalar_only){
        if(clvs_hash(key,h)){try{cache->append(h,position);}catch(...){cache->invalidate();throw;}}
        else{cache->scalar_only=false;cache->flat.clear();}
    }
    ++cache->size;
}
inline CLVSPackedIntTable* clvs_packed_dict(const V& v){if(!clvs_hash_enabled())return nullptr;auto p=dynamic_cast<LVSCompactIntDict*>(v.get());return p&&p->packed?p:nullptr;}
inline CLVSPackedIntTable* clvs_packed_set(const V& v){if(!clvs_hash_enabled())return nullptr;if(auto p=dynamic_cast<LVSCompactIntSet*>(v.get());p&&p->packed)return p;if(auto p=dynamic_cast<LVSCompactTypedIntSet*>(v.get());p&&p->packed)return p;return nullptr;}
inline LVSDictEntries& clvs_dict_entries(const V& v){
    if(auto p=dynamic_cast<LVSCompactIntDict*>(v.get()))return p->legacy_entries();
    if(auto p=dynamic_cast<LVSIndexedDict*>(v.get()))return p->flat.expose(p->dict_);
    return v->dict();
}
inline A& clvs_set_entries(const V& v){
    if(auto p=dynamic_cast<LVSCompactIntSet*>(v.get()))return p->legacy_entries();
    if(auto p=dynamic_cast<LVSCompactTypedIntSet*>(v.get()))return p->legacy_entries();
    if(auto p=dynamic_cast<LVSIndexedSet*>(v.get()))return p->flat.expose(p->a_);
    return v->a();
}
inline size_t clvs_dict_find(const V& v,const V& key){
    if(auto p=clvs_frozen_flat(v))return clvs_flat_find(v,*p,key);
    if(key->type_id==LVSId::SmallInt)if(auto p=clvs_packed_dict(v))return p->locate(key->small_value());
    auto p=dynamic_cast<LVSIndexedDict*>(v.get());auto& entries=clvs_dict_entries(v);
    return clvs_find(p?&p->index:nullptr,entries.size(),[&](size_t i)->const V&{return entries[i].first;},key);
}
inline size_t clvs_set_find(const V& v,const V& key){
    if(auto p=clvs_frozen_flat(v))return clvs_flat_find(v,*p,key);
    if(key->type_id==LVSId::SmallInt)if(auto p=clvs_packed_set(v))return p->locate(key->small_value());
    auto p=dynamic_cast<LVSIndexedSet*>(v.get());auto& entries=clvs_set_entries(v);
    return clvs_find(p?&p->index:nullptr,entries.size(),[&](size_t i)->const V&{return entries[i];},key);
}
inline size_t clvs_dict_find_small(const V& v,int64_t key){
    if(auto p=clvs_frozen_flat(v))return clvs_flat_find(v,*p,integer_small(key));
    if(auto p=clvs_packed_dict(v))return p->locate(key);
    auto p=dynamic_cast<LVSIndexedDict*>(v.get());auto& entries=clvs_dict_entries(v);
    return clvs_find_raw(p?&p->index:nullptr,entries.size(),[&](size_t i)->const V&{return entries[i].first;},true,hash<int64_t>{}(key),[&](const V& k){return clvs_equal_small(k,key);});
}
inline size_t clvs_dict_find_string(const V& v,const string& key){
    if(auto p=clvs_frozen_flat(v))return clvs_flat_find(v,*p,text(key));
    auto p=dynamic_cast<LVSIndexedDict*>(v.get());auto& entries=clvs_dict_entries(v);
    return clvs_find_raw(p?&p->index:nullptr,entries.size(),[&](size_t i)->const V&{return entries[i].first;},true,hash<string>{}(key),[&](const V& k){return k->type_id==LVSId::String&&k->sread()==key;});
}
inline size_t clvs_set_find_string(const V& v,const string& key){
    if(auto p=clvs_frozen_flat(v))return clvs_flat_find(v,*p,text(key));
    if(clvs_packed_set(v))return clvs_missing;
    auto p=dynamic_cast<LVSIndexedSet*>(v.get());auto& entries=clvs_set_entries(v);
    return clvs_find_raw(p?&p->index:nullptr,entries.size(),[&](size_t i)->const V&{return entries[i];},true,hash<string>{}(key),[&](const V& k){return k->type_id==LVSId::String&&k->sread()==key;});
}
inline size_t clvs_set_find_small(const V& v,int64_t key){
    if(auto p=clvs_frozen_flat(v))return clvs_flat_find(v,*p,integer_small(key));
    if(auto p=clvs_packed_set(v))return p->locate(key);
    auto p=dynamic_cast<LVSIndexedSet*>(v.get());auto& entries=clvs_set_entries(v);
    return clvs_find_raw(p?&p->index:nullptr,entries.size(),[&](size_t i)->const V&{return entries[i];},true,hash<int64_t>{}(key),[&](const V& k){return clvs_equal_small(k,key);});
}
inline void clvs_set_add_small(const V& v,int64_t key){if(auto p=clvs_packed_set(v)){p->put(key,0);return;}if(clvs_set_find_small(v,key)!=clvs_missing)return;auto k=integer_small(key);auto p=dynamic_cast<LVSIndexedSet*>(v.get());auto& entries=clvs_set_entries(v);size_t pos=entries.size();entries.push_back(k);clvs_append_index(p?&p->index:nullptr,pos,k);}
inline void clvs_set_add(const V& v,V key){
    if(key->type_id==LVSId::SmallInt)if(auto p=clvs_packed_set(v)){p->put(key->small_value(),0);return;}
    if(clvs_set_find(v,key)!=clvs_missing)return;
    auto p=dynamic_cast<LVSIndexedSet*>(v.get());auto& entries=clvs_set_entries(v);
    size_t pos=entries.size();entries.push_back(key);
    clvs_append_index(p?&p->index:nullptr,pos,key);
}
// Exact numeric equality with a byte, including integral floats. NCV
// checking remains the caller's responsibility.
inline int byte_query(const V& v){
    if(v->type_id==LVSId::SmallInt){auto n=v->small_value();return n>=0&&n<=255?static_cast<int>(n):-1;}
    if(v->is_integer()){auto n=v->i();if(n>=0&&n<=255)return n.convert_to<int>();}
    else if(v->type_id==LVSId::Float){double n=v->d();if(n>=0&&n<=255&&std::trunc(n)==n)return static_cast<int>(n);}
    return -1;
}
bool contains(V v,V x){require_comparable(x);
    if(auto p=clvs_native_bytes(v)){auto n=byte_query(x);return n>=0&&std::find(p->begin(),p->end(),static_cast<unsigned char>(n))!=p->end();}
    if(auto p=clvs_frozen_flat(v))return clvs_flat_find(v,*p,x)!=clvs_missing;
    if(v->type_id==LVSId::String)return v->sread().find(stringval(x))!=string::npos;
    if(v->type_id==LVSId::Dict){if(x->type_id==LVSId::SmallInt)if(auto p=clvs_packed_dict(v))return p->contains_key(x->small_value());return clvs_dict_find(v,x)!=clvs_missing;}
    if(v->type_id==LVSId::Set){if(x->type_id==LVSId::SmallInt)if(auto p=clvs_packed_set(v))return p->contains_key(x->small_value());return clvs_set_find(v,x)!=clvs_missing;}
    if(clvs_hash_enabled()&&x->type_id==LVSId::SmallInt){auto key=x->small_value();if(v->type_id==LVSId::List)if(auto p=clvs_native_list(v))return p->native_values.contains(key);if(v->type_id==LVSId::Tuple)if(auto p=clvs_native_tuple(v)){return p->native_values.contains(key);}}
    if(v->type_id==LVSId::List||v->type_id==LVSId::Tuple||v->type_id==LVSId::Bytes){for(const auto& item:clvs_sequence(v))if(equal(item,x))return true;return false;}
    for(const auto& item:iterable(v))if(equal(item,x))return true;
    return false;
}
size_t idx(V k,size_t n){auto i=small(k);if(i<0)i+=static_cast<long long>(n);if(i<0||static_cast<unsigned long long>(i)>=n)throw Error("IndexError: index out of bounds");return size_t(i);}
void dictput(V v,V k,V x){
    if(k->type_id==LVSId::SmallInt&&x->type_id==LVSId::SmallInt)if(auto p=clvs_packed_dict(v)){p->put(k->small_value(),x->small_value());return;}
    auto& entries=clvs_dict_entries(v);auto pos=clvs_dict_find(v,k);
    if(pos!=clvs_missing){entries[pos].second=x;return;}
    auto p=dynamic_cast<LVSIndexedDict*>(v.get());pos=entries.size();
    k=snapshot_dict_key(k);entries.push_back({k,x});clvs_append_index(p?&p->index:nullptr,pos,k);
}
inline void clvs_dict_put_small(const V& v,int64_t key,V x){if(x->type_id==LVSId::SmallInt)if(auto p=clvs_packed_dict(v)){p->put(key,x->small_value());return;}auto pos=clvs_dict_find_small(v,key);auto& entries=clvs_dict_entries(v);if(pos!=clvs_missing){entries[pos].second=std::move(x);return;}auto k=integer_small(key);auto p=dynamic_cast<LVSIndexedDict*>(v.get());pos=entries.size();entries.push_back({k,std::move(x)});clvs_append_index(p?&p->index:nullptr,pos,k);}
inline void clvs_dict_put_string(const V& v,const string& key,V x){auto pos=clvs_dict_find_string(v,key);auto& entries=clvs_dict_entries(v);if(pos!=clvs_missing){entries[pos].second=std::move(x);return;}auto k=text(key);auto p=dynamic_cast<LVSIndexedDict*>(v.get());pos=entries.size();entries.push_back({k,std::move(x)});clvs_append_index(p?&p->index:nullptr,pos,k);}
V indexv(V v,V k){
    if(auto p=systcm_types::pointer(v))return p->read(k);
    if(auto p=clvs_native_bytes(v))return integer_small((*p)[idx(k,p->size())]);
    if(!clvs_external_native)if(auto p=clvs_frozen_flat(v)){
        if(v->type_id==LVSId::List)return p->atoms[idx(k,p->atoms.size())].thaw();
        if(v->type_id==LVSId::Dict){auto pos=clvs_flat_find(v,*p,k);if(pos==clvs_missing)throw Error("KeyError: "+show(k));return p->atoms[pos*2+1].thaw();}
    }
    if(v->type_id==LVSId::Dict){if(k->type_id==LVSId::SmallInt)if(auto p=clvs_packed_dict(v)){int64_t value;if(!p->get(k->small_value(),value))throw Error("KeyError: "+show(k));return integer_small(value);}auto pos=clvs_dict_find(v,k);if(pos!=clvs_missing)return clvs_dict_entries(v)[pos].second;throw Error("KeyError: "+show(k));}
    if(v->type_id==LVSId::Set)throw Error("set is not indexable");
    if(clvs_hash_enabled()&&v->type_id==LVSId::List){if(auto p=clvs_native_list(v))return integer_small(p->native_values.get(idx(k,p->native_values.size())));if(auto p=clvs_scalar_list(v))return p->read(idx(k,p->size()));}
    if(clvs_hash_enabled()&&v->type_id==LVSId::Tuple)if(auto p=clvs_native_tuple(v))return integer_small(p->native_values.get(idx(k,p->native_length)));
    if(v->type_id==LVSId::List||v->type_id==LVSId::Tuple||v->type_id==LVSId::Bytes){auto a=clvs_sequence(v);return a.at(idx(k,a.size()));}
    if(v->type_id==LVSId::String){
        CLVSStringIndex local;auto& index=clvs_string_index(v,local);
        const auto& str=v->sread();auto j=idx(k,index.size(str));index.build(str);
        return text(str.substr(index.byte_offset(j,str.size()),index.byte_width(j,str.size())));
    }
    auto a=iterable(v);return a.at(idx(k,a.size()));
}
cpp_int parseint(string s){if(s.empty())throw Error("invalid integer");cpp_int r=0;size_t j=0;bool neg=false;if(s[0]=='-'||s[0]=='+'){neg=s[0]=='-';j++;}if(j==s.size())throw Error("invalid integer");for(;j<s.size();j++){if(!isdigit((unsigned char)s[j]))throw Error("invalid integer");r=r*10+(s[j]-'0');}return neg?-r:r;}
V op(string o,V a,V b){if(o=="=="||o=="!=")return make_lumino_bool(equal(a,b)==(o=="=="));if(o=="<"||o==">"||o=="<="||o==">="){return make_lumino_bool(o=="<"?lessv(a,b):o==">"?lessv(b,a):o=="<="?!lessv(b,a):!lessv(a,b));}if(o=="in"||o=="NOT in")return make_lumino_bool(contains(b,a)==(o=="in"));if(a->k()=="set"&&b->k()=="set"&&(o=="BAND"||o=="BOR"||o=="XOR"||o=="-")){A r;for(auto&x:a->a())if(o=="BOR"||(contains(b,x)==(o=="BAND")))r.push_back(x);if(o=="BOR"||o=="XOR")for(auto&x:b->a())if(!contains(a,x))r.push_back(x);return arr(r,"set");}if(o=="+"&&a->k()=="string"&&b->k()=="string")return text(a->sread()+b->sread());if(o=="+"&&a->k()=="lst"&&b->k()=="lst"){if(clvs_hash_enabled())if(auto x=clvs_native_list(a))if(auto y=clvs_native_list(b)){auto n=x->native_values.size(),m=y->native_values.size();if(n>A{}.max_size()||m>A{}.max_size()-n)throw Error("list too large");return gc_make<LVSCompactIntList>(x->native_values.joined(y->native_values));}auto x=a->a();x.insert(x.end(),b->a().begin(),b->a().end());return arr(x);}if(o=="*"&&(a->k()=="string"||a->k()=="lst")&&b->k()=="int"){if(asint(b)<=0)return a->k()=="string"?text(""):arr();if(a->k()=="string"&&a->sread().empty())return text("");if(a->k()=="lst"&&clvs_collection_size(a)==0)return arr();auto n=small(b);if(a->k()=="string"){string r;if(static_cast<unsigned long long>(n)>r.max_size()/a->sread().size())throw Error("repetition too large");multitasks_impl::memory_preflight(static_cast<size_t>(n)*a->sread().size());r.reserve(static_cast<size_t>(n)*a->sread().size());for(long long j=0;j<n;j++)r+=a->sread();return text(r); }A r;if(clvs_hash_enabled())if(auto p=clvs_native_list(a)){auto size=p->native_values.size();if(static_cast<unsigned long long>(n)>r.max_size()/size)throw Error("repetition too large");multitasks_impl::memory_preflight(static_cast<size_t>(n)*size,sizeof(V));return gc_make<LVSCompactIntList>(p->native_values.repeated(static_cast<size_t>(n)));}auto items=clvs_sequence(a);if(static_cast<unsigned long long>(n)>r.max_size()/items.size())throw Error("repetition too large");multitasks_impl::memory_preflight(static_cast<size_t>(n)*items.size(),sizeof(V));r.reserve(static_cast<size_t>(n)*items.size());for(long long j=0;j<n;j++)r.insert(r.end(),items.begin(),items.end());return arr(std::move(r));}if(a->is_integer()&&b->is_integer()){
#if defined(__GNUC__) || defined(__clang__)
if(a->type_id==LVSId::SmallInt&&b->type_id==LVSId::SmallInt){int64_t x=a->small_value(),y=b->small_value(),r=0;if(o=="+"&&!__builtin_add_overflow(x,y,&r))return integer_small(r);if(o=="-"&&!__builtin_sub_overflow(x,y,&r))return integer_small(r);if(o=="*"&&!__builtin_mul_overflow(x,y,&r))return integer_small(r);if((o=="/%"||o=="%")&&y!=0&&(x!=INT64_MIN||y!=-1)){auto q=x/y,m=x%y;if(m!=0&&((m<0)!=(y<0))){--q;m+=y;}return integer_small(o=="/%"?q:m);}if(o=="BAND")return integer_small(x&y);if(o=="BOR")return integer_small(x|y);if(o=="XOR")return integer_small(x^y);}
#endif
cpp_int x=a->i(),y=b->i();if(o=="+")return integer(x+y);if(o=="-")return integer(x-y);if(o=="*")return integer(x*y);if(o=="BAND")return integer(x&y);if(o=="BOR")return integer(x|y);if(o=="XOR")return integer(x^y);if(o=="LSHIFT"||o=="RSHIFT"){if(y<0||y>numeric_limits<unsigned>::max())throw Error("invalid shift");unsigned n=y.convert_to<unsigned>();if(o=="LSHIFT")return integer(x<<n);return integer(x>>n);}if(o=="/%"||o=="%"){if(y==0)throw Error("ZeroDivisionError: division by zero");cpp_int q=x/y,r=x%y;if(r!=0&&((r<0)!=(y<0))){q--;r+=y;}return integer(o=="/%"?q:r);}if(o=="**"&&y>=0){cpp_int r=1;while(y!=0){if((y&1)!=0)r*=x;y>>=1;if(y!=0)x*=x;}return integer(r);}}
if(a->k()=="complex"||b->k()=="complex"){auto x=a->k()=="complex"?a->z():complex<double>(real(a)),y=b->k()=="complex"?b->z():complex<double>(real(b));auto r=val("complex");if(o=="+")r->z()=x+y;else if(o=="-")r->z()=x-y;else if(o=="*")r->z()=x*y;else if(o=="/"){if(y==complex<double>())throw Error("ZeroDivisionError");r->z()=x/y;}else if(o=="**")r->z()=pow(x,y);else throw Error("unsupported complex operator");return r;}
if(o=="/")return num(exact_division(a,b));double x=real(a),y=real(b);if(o=="+")return num(x+y);if(o=="-")return num(x-y);if(o=="*")return num(x*y);if(o=="**")return num(pow(x,y));if(o=="/"||o=="/%"||o=="%"){if(y==0)throw Error("ZeroDivisionError: division by zero");if(o=="/")return num(x/y);if(o=="/%")return num(floor(x/y));return num(x-floor(x/y)*y);}throw Error("unknown operator "+o);}
struct Binding{V v;string type;bool constant=false,tmp=false;};struct Scope:enable_shared_from_this<Scope>{S parent_;S& parent(){return parent_;}weak_ptr<Scope> root;map<string,Binding> data;function<void(string)> resolver;Scope(S p=nullptr):parent_(p){if(p)root=p->root;}S owner(string n){if(data.count(n))return shared_from_this();if(resolver){resolver(n);if(data.count(n))return shared_from_this();}if(parent_)return parent_->owner(n);throw Error("undefined name "+n);}Binding& binding(const string& n){auto i=data.find(n);if(i!=data.end())return i->second;if(resolver){resolver(n);i=data.find(n);if(i!=data.end())return i->second;}if(parent_)return parent_->binding(n);throw Error("undefined name "+n);}V get(const string& n){auto v=binding(n).v;if(v->type_id==LVSId::Unset)throw Error("uninitialized variable "+n);return v;}void cleanup(){for(auto it=data.begin();it!=data.end();)if(it->second.tmp)it=data.erase(it);else ++it;}};
inline thread_local vector<weak_ptr<Scope>> lvs_gc_scopes;
S scope(S p=nullptr){auto s=make_shared<Scope>(p);adaptive_counts::add(adaptive_counts::scopes);if(!p)s->root=s;if(lvs_gc_enabled){lvs_gc_scopes.emplace_back(s);++lvs_gc_debt;}return s;}
// A conservative cycle collector: count the actual known strong graph edges,
// then mark all externally owned nodes. Native/opaque captures count as roots.
template<class VE,class SE> void gc_value_edges(const V& v,VE value_edge,SE scope_edge){
    switch(v->type_id){
    case LVSId::List:for(auto& x:static_cast<LVSList*>(v.get())->a_)value_edge(x);break;
    case LVSId::Tuple:{
        if(clvs_native_tuple(v))break;
        auto& items=static_cast<LVSTuple*>(v.get())->a_;
        if(auto f=dynamic_cast<CLVSFixedTupleStorage*>(v.get())){for(auto& x:f->view(items))value_edge(x);}
        else for(auto& x:items)value_edge(x);break;
    }
    case LVSId::Set:for(auto& x:static_cast<LVSSet*>(v.get())->a_)value_edge(x);break;
    case LVSId::Dict:for(auto& x:static_cast<LVSDict*>(v.get())->dict_){value_edge(x.first);value_edge(x.second);}break;
    case LVSId::Function:case LVSId::Class:case LVSId::Instance:scope_edge(v->scope());value_edge(v->parent());break;
    case LVSId::Module:case LVSId::Enum:scope_edge(v->scope());break;
    case LVSId::WebElement:scope_edge(v->scope());for(auto& x:v->a())value_edge(x);break;
    case LVSId::WebCallback:value_edge(v->parent());for(auto& x:v->a())value_edge(x);break;
    case LVSId::Named:for(auto& x:v->a())value_edge(x);break;
    case LVSId::StringView:value_edge(v->parent());break;
    default:break;
    }
}
inline void gc_clear_value(const V& v){
    switch(v->type_id){
    case LVSId::List:{auto p=static_cast<LVSList*>(v.get());p->a_.clear();p->flat.reset();break;}
    case LVSId::Tuple:if(auto f=dynamic_cast<CLVSFixedTupleStorage*>(v.get())){f->data.reset();f->length=0;}static_cast<LVSTuple*>(v.get())->a_.clear();break;
    case LVSId::Set:{auto p=static_cast<LVSSet*>(v.get());p->a_.clear();p->flat.reset();break;}
    case LVSId::Dict:{auto p=static_cast<LVSDict*>(v.get());p->dict_.clear();p->flat.reset();break;}
    case LVSId::Function:case LVSId::Class:case LVSId::Instance:v->scope().reset();v->parent().reset();break;
    case LVSId::Module:case LVSId::Enum:v->scope().reset();break;
    case LVSId::WebElement:v->scope().reset();v->a().clear();break;
    case LVSId::WebCallback:v->parent().reset();v->a().clear();break;
    case LVSId::Named:v->a().clear();break;
    case LVSId::StringView:v->parent().reset();break;
    default:break;
    }
}
inline size_t gc_collect(){
    if(!lvs_gc_enabled)return 0;
    struct Entry{V v;S s;size_t incoming=0;bool marked=false;};
    auto prune=[](auto& registry){registry.erase(remove_if(registry.begin(),registry.end(),[](auto& w){return w.expired();}),registry.end());};
    // Remove dead weak handles before sizing the scratch graph.
    prune(lvs_gc_values);prune(lvs_gc_scopes);
    vector<Entry> live;live.reserve(lvs_gc_values.size()+lvs_gc_scopes.size());
    unordered_map<const void*,size_t> index;
    for(auto& w:lvs_gc_values)if(auto v=w.lock()){if(index.emplace(v.get(),live.size()).second)live.push_back({std::move(v),{}});}
    for(auto& w:lvs_gc_scopes)if(auto s=w.lock()){if(index.emplace(s.get(),live.size()).second)live.push_back({{},std::move(s)});}
    auto edges=[&](const Entry& n,auto visit){
        auto value_edge=[&](const V& p){if(p){auto it=index.find(p.get());if(it!=index.end())visit(it->second);}};
        auto scope_edge=[&](const S& p){if(p){auto it=index.find(p.get());if(it!=index.end())visit(it->second);}};
        if(n.v)gc_value_edges(n.v,value_edge,scope_edge);
        else{scope_edge(n.s->parent());for(auto& p:n.s->data)value_edge(p.second.v);}
    };
    for(auto& n:live)edges(n,[&](size_t j){++live[j].incoming;});
    vector<size_t> pending;
    auto mark=[&](size_t j){if(!live[j].marked){live[j].marked=true;pending.push_back(j);}};
    for(size_t j=0;j<live.size();++j){auto& n=live[j];auto refs=n.v?n.v.use_count():n.s.use_count();if(refs>static_cast<long>(n.incoming)+1)mark(j);}
    while(!pending.empty()){auto j=pending.back();pending.pop_back();edges(live[j],mark);}
    size_t collected=0;
    for(auto& n:live)if(!n.marked){++collected;if(n.v)gc_clear_value(n.v);else{n.s->data.clear();n.s->parent().reset();n.s->resolver={};}}
    live.clear();
    prune(lvs_gc_values);prune(lvs_gc_scopes);lvs_gc_debt=0;
    lvs_gc_threshold=max<size_t>(adaptive_low_memory_enabled?768:2048,lvs_gc_values.size()+lvs_gc_scopes.size());
    if(adaptive_low_memory_enabled){
        auto trim=[](auto& registry){if(registry.capacity()>registry.size()*2+1024)try{registry.shrink_to_fit();}catch(...){}};
        trim(lvs_gc_values);trim(lvs_gc_scopes);
        for(auto& e:clvs_string_cache.entries)if(e.owner.expired()){e.index.reset();e.owner.reset();e.data=nullptr;e.bytes=0;}
    }
    return collected;
}
inline void gc_maybe(){if(lvs_gc_enabled&&lvs_gc_debt>=lvs_gc_threshold)gc_collect();}
inline void gc_disable_for_native(){lvs_gc_enabled=false;lvs_gc_values.clear();lvs_gc_scopes.clear();lvs_gc_debt=0;}
bool has(const vector<string>& a,const string& x){return find(a.begin(),a.end(),x)!=a.end();}string dtype(const vector<string>& a){for(auto&t:a)if(t!="const"&&t!="tmp"&&t!="global")return t;return "any";} string typenamev(V v){if(v->k()=="instance")return v->sread();if(v->k()=="web_element"||v->k()=="native"||v->k()=="function"||v->k()=="class"||v->k()=="enumval"||v->k()=="module")return "any";return v->k();}
inline bool lvs_accepts_simple(const V& v,const string& type){
    if(type=="any")return true;
    switch(v->type_id){
    case LVSId::Unset:return true;
    case LVSId::SmallInt:case LVSId::BigInt:return type=="int";
    case LVSId::Float:return type=="float";case LVSId::Bool:return type=="bool";
    case LVSId::String:return type=="string"||type=="str";default:return false;
    }
}
V check(V v,string t){
    if(lvs_accepts_simple(v,t))return v;
    if(auto type=systcm_types::parse(t)){
        // Existing user-defined classes with a bare fixed-width name keep their identity.
        if(v->type_id==LVSId::Instance)for(auto c=v->parent();c;c=c->parent())if(c->sread()==t)return v;
        return systcm_types::convert(*type,v);
    }
    if(auto type=systcm_types::pointer_type(t)){if(systcm_types::matches_pointer(v,type))return v;throw Error("expected "+t+", got incompatible pointer");}
    auto sep=t.find(':');
    if(sep!=string::npos){
        string kind=t.substr(0,sep),element=t.substr(sep+1);
        if(v->k()!=kind)throw Error("expected "+kind+", got "+v->k());
        if(element=="int"&&(kind=="lst"||kind=="tuple")&&clvs_hash_enabled()){
            auto lt=dynamic_cast<LVSTypedList*>(v.get());auto tt=dynamic_cast<LVSTypedTuple*>(v.get());
            if(kind=="lst"&&lt&&lt->element_type=="int"&&clvs_native_list(v))return v;
            if(kind=="tuple"&&tt&&tt->element_type=="int"&&clvs_native_tuple(v))return v;
            bool already_typed=(lt&&lt->element_type=="int")||(tt&&tt->element_type=="int");
            // A typed conversion needs an independent list object, not an
            // eager copy of the packed payload. Both detach on mutation.
            if(kind=="lst"&&!already_typed)if(auto p=clvs_native_list(v))return gc_make<LVSCompactTypedIntList>(p->native_values);
            vector<int64_t> items;if(!already_typed&&clvs_small_values(v,items)){
                if(kind=="lst")return gc_make<LVSCompactTypedIntList>(std::move(items));
                return gc_make<LVSCompactTypedIntTuple>(items);
            }
        }
        if(kind=="lst"&&clvs_hash_enabled()&&(element=="float"||element=="bool")){
            if(auto p=clvs_scalar_list(v);p&&p->element_type==element)return v;
            // Avoid losing any previously shared/escaped scalar wrappers. Start
            // packed only from a new empty list. Existing boxed lists stay boxed.
            if(!dynamic_cast<const LVSTypedList*>(v.get())&&clvs_collection_size(v)==0)return gc_make<LVSCompactScalarList>(element);
        }
        V result;
        if(kind=="lst"){
            auto typed=dynamic_cast<const LVSTypedList*>(v.get());
            if(typed&&typed->element_type==element){for(const auto& item:v->a())check(item,element);return v;}
            result=gc_make<LVSTypedList>(element);
        }else if(kind=="set"){
            auto typed=dynamic_cast<const LVSTypedSet*>(v.get());
            if(typed&&typed->element_type==element){for(const auto& item:v->a())check(item,element);return v;}
            if(element=="int")result=gc_make<LVSCompactTypedIntSet>();else result=gc_make<LVSTypedSet>(element);
        }else if(kind=="tuple"){
            auto typed=dynamic_cast<const LVSTypedTuple*>(v.get());
            auto items=clvs_sequence(v);
            if(typed&&typed->element_type==element){for(const auto& item:items)check(item,element);return v;}
            A checked;checked.reserve(items.size());
            for(const auto& item:items)checked.push_back(check(item,element));
            return gc_make<LVSFixedTypedTuple>(element,std::move(checked));
        }else throw Error("unknown collection type "+kind);
        if(kind!="set")result->a().reserve(v->a().size());
        for(const auto& item:v->a()){
            auto checked=check(item,element);
            if(kind=="set")clvs_set_add(result,checked);else result->a().push_back(checked);
        }
        return result;
    }if(t=="VOID")t="void";if(t=="str")t="string";if(t=="float"&&v->is_integer())return num(real(v));if(t=="byte"&&v->k()=="int"&&v->i()>=0&&v->i()<=255)return v;if(t=="char"&&v->k()=="string"&&string_group_count(v->sread())==1)return v;if(v->k()=="instance"){for(auto c=v->parent();c;c=c->parent())if(c->sread()==t)return v;}if(t==v->k())return v;throw Error("expected "+t+", got "+v->k());}
inline V list_element(V list,V value){
    if(!list)return value;
    if(list->type_id==LVSId::List){
        if(auto typed=dynamic_cast<const LVSTypedList*>(list.get()))return check(std::move(value),typed->element_type);
    }else if(list->type_id==LVSId::Set){
        if(auto typed=dynamic_cast<const LVSTypedSet*>(list.get()))return check(std::move(value),typed->element_type);
    }
    return value;
}
inline bool clvs_scalar_append(const V& list,const V& item){
    if((item->type_id==LVSId::Float||item->type_id==LVSId::Bool)&&clvs_hash_enabled()&&item.use_count()==1)if(auto p=clvs_scalar_list(list);p&&p->accepts(item)){p->append(item);return true;}
    return false;
}
inline void clvs_list_append(const V& list,V value){
    auto item=list_element(list,std::move(value));
    if(clvs_scalar_append(list,item))return;
    if(clvs_hash_enabled()&&item->type_id==LVSId::SmallInt)
        if(auto p=clvs_native_list(list)){p->native_values.push_back(item->small_value());return;}
    list->a().push_back(std::move(item));
}
inline void clvs_sequence_sort(const V& v){
    if(clvs_hash_enabled())if(auto p=clvs_native_list(v)){p->native_values.sort();return;}
    auto& items=v->a();stable_sort(items.begin(),items.end(),lessv);
}
inline V clvs_boxed_pop(const V& v){
    auto& items=v->a();if(items.empty())throw Error("IndexError: index out of bounds");
    auto value=std::move(items.back());items.pop_back();return value;
}
inline V clvs_list_pop(const V& v){
    if(clvs_hash_enabled())if(auto p=clvs_scalar_list(v)){if(!p->size())throw Error("IndexError: index out of bounds");return p->erase_at(p->size()-1);}
    if(clvs_hash_enabled())if(auto p=clvs_native_list(v))return integer_small(p->native_values.pop_back());
    return clvs_boxed_pop(v);
}
void declare(S s,string n,string t,V v,bool constant=false,bool tmp=false){if(s->data.count(n))throw Error("already declared: "+n);s->data[n]={check(v,t),t,constant,tmp};}void put(S s,const string& n,V v){auto&b=s->binding(n);if(b.constant)throw Error("Cannot modify constant "+n);b.v=check(v,b.type);}struct Jump{string k,target;V v;};struct Exit{int code;};
string readfile(fs::path p){ifstream f(p,ios::binary);if(!f)throw Error("cannot open "+p.string());string r((istreambuf_iterator<char>(f)),{});if(r.compare(0,3,"\xef\xbb\xbf")==0)r.erase(0,3);return r;}



#include "worker_memory.hpp"
