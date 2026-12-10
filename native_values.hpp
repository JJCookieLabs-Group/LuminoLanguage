#pragma once
#ifdef _WIN32
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <shellapi.h>
#include <winhttp.h>
#include <windows.h>
#endif
#include <boost/multiprecision/cpp_int.hpp>
#include <boost/asio.hpp>
#include <cstdlib>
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
#include <unordered_map>
using namespace std; using boost::multiprecision::cpp_int; namespace fs=std::filesystem;
struct Error:runtime_error{using runtime_error::runtime_error;}; struct Incomplete:Error{using Error::Error;};
struct Node; using N=shared_ptr<Node>; struct Node{string kind_,t,u; vector<N> children_; vector<string> names; int line=0;string& k(){return kind_;}vector<N>& a(){return children_;}};
N node(string k,string t="",vector<N> a={}){auto n=make_shared<Node>();n->k()=k;n->t=t;n->a()=move(a);return n;}
#include "native_lvs.hpp"
struct Value;struct Scope;using Val=Value;using V=shared_ptr<Value>;using S=shared_ptr<Scope>;using A=vector<V>;
#include "native_lvs_values.hpp"
cpp_int asint(V v){if(v->k()!="int")throw Error("expected int");return v->i();} double real(V v){if(v->type_id==LVSId::Float)return v->d();if(v->type_id==LVSId::SmallInt)return static_cast<double>(v->small_value());if(v->type_id==LVSId::BigInt)return v->i().convert_to<double>();throw Error("expected number");} long long small(V v){if(v->type_id==LVSId::SmallInt)return v->small_value();auto n=asint(v);if(n>LLONG_MAX||n<LLONG_MIN)throw Error("integer too large for index");return n.convert_to<long long>();} string stringval(V v){if(v->k()!="string")throw Error("expected string");return v->s();} bool numeric(V v){return v->is_integer()||v->type_id==LVSId::Float;} bool truth(V v){if(v->k()=="void")return false;if(v->k()=="bool")return v->b();if(v->k()=="int")return v->i()!=0;if(v->k()=="float")return v->d()!=0;if(v->k()=="string")return !v->s().empty();if(v->k()=="lst"||v->k()=="tuple"||v->k()=="set"||v->k()=="bytes")return !clvs_sequence(v).empty();if(v->k()=="dct")return !v->dict().empty();return true;}
string show(V v,int depth=0){if(depth>12)return "...";if(v->k()=="int")return v->i().str();if(v->k()=="float"){ostringstream s;s<<setprecision(15)<<v->d();string r=s.str();if(isfinite(v->d())&&r.find_first_of(".eE")==string::npos)r+=".0";return r;}if(v->k()=="bool")return v->b()?"TRUE":"FALSE";if(v->k()=="void")return "VOID";if(v->k()=="string"||v->k()=="enumval")return v->s();if(v->k()=="complex"){ostringstream s;s<<v->z();return s.str();}if(v->k()=="lst"||v->k()=="set"||v->k()=="tuple"||v->k()=="bytes"||v->k()=="dct"){string r=v->k()=="dct"||v->k()=="set"?"{":v->k()=="tuple"?"(":"[";if(v->k()=="dct"){for(auto&x:v->dict()){if(r.size()>1)r+=", ";r+=show(x.first,depth+1)+": "+show(x.second,depth+1);}}else for(const auto&x:clvs_sequence(v)){if(r.size()>1)r+=", ";r+=show(x,depth+1);}return r+(v->k()=="dct"||v->k()=="set"?"}":v->k()=="tuple"?")":"]");}return "<"+v->k()+" "+v->label()+">";}
bool equal(V a,V b,int depth=0){if(a==b)return true;if(depth>50)return false;if(a->k()!=b->k()){return numeric(a)&&numeric(b)&&real(a)==real(b);}if(a->is_integer()){if(a->type_id==LVSId::SmallInt&&b->type_id==LVSId::SmallInt)return a->small_value()==b->small_value();return a->i()==b->i();}if(a->k()=="float")return a->d()==b->d();if(a->k()=="bool")return a->b()==b->b();if(a->k()=="string")return a->s()==b->s();if(a->k()=="void")return true;if(a->k()=="lst"||a->k()=="tuple"||a->k()=="bytes"){auto av=clvs_sequence(a),bv=clvs_sequence(b);if(av.size()!=bv.size())return false;for(size_t i=0;i<av.size();i++)if(!equal(av[i],bv[i],depth+1))return false;return true;}if(a->k()=="set"){if(a->a().size()!=b->a().size())return false;for(auto&x:a->a()){bool ok=false;for(auto&y:b->a())if(equal(x,y,depth+1)){ok=true;break;}if(!ok)return false;}return true;}if(a->k()=="dct"){if(a->dict().size()!=b->dict().size())return false;for(auto&x:a->dict()){bool ok=false;for(auto&y:b->dict())if(equal(x.first,y.first,depth+1)&&equal(x.second,y.second,depth+1)){ok=true;break;}if(!ok)return false;}return true;}if(a->k()=="complex")return a->z()==b->z();return false;}
bool lessv(V a,V b){if(a->is_integer()&&b->is_integer()){if(a->type_id==LVSId::SmallInt&&b->type_id==LVSId::SmallInt)return a->small_value()<b->small_value();return a->i()<b->i();}if(numeric(a)&&numeric(b))return real(a)<real(b);if(a->k()=="string"&&b->k()=="string")return a->s()<b->s();throw Error("incomparable types");}
A tupleargs(V v){if(v->k()!="tuple")throw Error("function arguments must be a tuple; use () or (value,)");return clvs_sequence(v).copy();}
A iterable(V v){if(v->k()=="lst"||v->k()=="set"||v->k()=="tuple"||v->k()=="bytes")return clvs_sequence(v).copy();A a;if(v->k()=="dct"){for(auto&x:v->dict())a.push_back(x.first);return a;}if(v->k()=="string"){for(size_t i=0;i<v->s().size();){size_t j=i+1;while(j<v->s().size()&&((unsigned char)v->s()[j]&0xc0)==0x80)j++;a.push_back(text(v->s().substr(i,j-i)));i=j;}return a;}throw Error("not iterable");}
// Ordered vectors remain the canonical collection representation. Only stable
// scalar keys are indexed; mutable/composite keys retain the legacy scan.
// The old SDK exposes mutable references (including to scalar payloads).
// Disable host indexing for the rest of the process before loading a native DLL.
inline bool clvs_external_native=false;
inline bool clvs_hash_enabled(){
    static const bool configured=[](){auto e=std::getenv("LUMINO_CLVS");return !e||string(e)!="0";}();
    return configured&&!clvs_external_native;
}
inline bool clvs_hash(const V& key,size_t& h){
    // Use the same numeric equivalence as equal(), including int/float
    // and signed zero. Large integer collisions are resolved by equal().
    if(numeric(key)){h=hash<double>{}(real(key));return true;}
    switch(key->type_id){
    case LVSId::String:h=hash<string>{}(key->s());return true;
    case LVSId::Bool:h=key->b()?1:0;return true;
    case LVSId::Void:h=2;return true;
    default:return false;
    }
}
inline constexpr size_t clvs_missing=static_cast<size_t>(-1);
template<class KeyAt>
size_t clvs_find(CLVSHashIndex* cache,size_t n,KeyAt key_at,const V& key){
    size_t h;
    if(cache&&clvs_hash_enabled()&&clvs_hash(key,h)){
        if(!cache->valid||cache->size!=n){
            cache->entries.clear();cache->scalar_only=true;
            cache->entries.reserve(n);
            for(size_t i=0;i<n;++i){size_t kh;if(!clvs_hash(key_at(i),kh)){cache->scalar_only=false;cache->entries.clear();break;}cache->entries.emplace(kh,i);}
            cache->size=n;cache->valid=true;
        }
        if(cache->scalar_only){
            size_t found=clvs_missing;
            auto range=cache->entries.equal_range(h);
            for(auto it=range.first;it!=range.second;++it)
                if(it->second<found&&equal(key_at(it->second),key))found=it->second;
            return found;
        }
    }
    for(size_t i=0;i<n;++i)if(equal(key_at(i),key))return i;
    return clvs_missing;
}
inline void clvs_append_index(CLVSHashIndex* cache,size_t position,const V& key){
    if(!cache||!cache->valid||!clvs_hash_enabled())return;
    if(cache->size!=position){cache->invalidate();return;}
    size_t h;
    if(cache->scalar_only){
        if(clvs_hash(key,h))cache->entries.emplace(h,position);
        else{cache->scalar_only=false;cache->entries.clear();}
    }
    ++cache->size;
}
inline LVSDictEntries& clvs_dict_entries(const V& v){
    if(auto p=dynamic_cast<LVSIndexedDict*>(v.get()))return p->dict_;
    return v->dict();
}
inline A& clvs_set_entries(const V& v){
    if(auto p=dynamic_cast<LVSIndexedSet*>(v.get()))return p->a_;
    return v->a();
}
inline size_t clvs_dict_find(const V& v,const V& key){
    auto p=dynamic_cast<LVSIndexedDict*>(v.get());auto& entries=clvs_dict_entries(v);
    return clvs_find(p?&p->index:nullptr,entries.size(),[&](size_t i)->const V&{return entries[i].first;},key);
}
inline size_t clvs_set_find(const V& v,const V& key){
    auto p=dynamic_cast<LVSIndexedSet*>(v.get());auto& entries=clvs_set_entries(v);
    return clvs_find(p?&p->index:nullptr,entries.size(),[&](size_t i)->const V&{return entries[i];},key);
}
inline void clvs_set_add(const V& v,V key){
    if(clvs_set_find(v,key)!=clvs_missing)return;
    auto p=dynamic_cast<LVSIndexedSet*>(v.get());auto& entries=clvs_set_entries(v);
    size_t pos=entries.size();entries.push_back(key);
    clvs_append_index(p?&p->index:nullptr,pos,key);
}
bool contains(V v,V x){
    if(v->type_id==LVSId::String)return v->s().find(stringval(x))!=string::npos;
    if(v->type_id==LVSId::Dict)return clvs_dict_find(v,x)!=clvs_missing;
    if(v->type_id==LVSId::Set)return clvs_set_find(v,x)!=clvs_missing;
    if(v->type_id==LVSId::List||v->type_id==LVSId::Tuple||v->type_id==LVSId::Bytes){for(const auto& item:clvs_sequence(v))if(equal(item,x))return true;return false;}
    for(const auto& item:iterable(v))if(equal(item,x))return true;
    return false;
}
size_t idx(V k,size_t n){auto i=small(k);if(i<0)i+=static_cast<long long>(n);if(i<0||static_cast<unsigned long long>(i)>=n)throw Error("IndexError: index out of bounds");return size_t(i);}
void dictput(V v,V k,V x){
    auto pos=clvs_dict_find(v,k);auto& entries=clvs_dict_entries(v);
    if(pos!=clvs_missing){entries[pos].second=x;return;}
    auto p=dynamic_cast<LVSIndexedDict*>(v.get());pos=entries.size();
    entries.push_back({k,x});clvs_append_index(p?&p->index:nullptr,pos,k);
}
V indexv(V v,V k){
    if(v->type_id==LVSId::Dict){auto pos=clvs_dict_find(v,k);if(pos!=clvs_missing)return clvs_dict_entries(v)[pos].second;throw Error("KeyError: "+show(k));}
    if(v->type_id==LVSId::Set)throw Error("set is not indexable");
    if(v->type_id==LVSId::List||v->type_id==LVSId::Tuple||v->type_id==LVSId::Bytes){auto a=clvs_sequence(v);return a.at(idx(k,a.size()));}
    auto a=iterable(v);return a.at(idx(k,a.size()));
}
cpp_int parseint(string s){if(s.empty())throw Error("invalid integer");cpp_int r=0;size_t j=0;bool neg=false;if(s[0]=='-'||s[0]=='+'){neg=s[0]=='-';j++;}if(j==s.size())throw Error("invalid integer");for(;j<s.size();j++){if(!isdigit((unsigned char)s[j]))throw Error("invalid integer");r=r*10+(s[j]-'0');}return neg?-r:r;}
V op(string o,V a,V b){if(o=="=="||o=="!=")return make_lumino_bool(equal(a,b)==(o=="=="));if(o=="<"||o==">"||o=="<="||o==">="){return make_lumino_bool(o=="<"?lessv(a,b):o==">"?lessv(b,a):o=="<="?!lessv(b,a):!lessv(a,b));}if(o=="in"||o=="NOT in")return make_lumino_bool(contains(b,a)==(o=="in"));if(a->k()=="set"&&b->k()=="set"&&(o=="BAND"||o=="BOR"||o=="XOR"||o=="-")){A r;for(auto&x:a->a())if(o=="BOR"||(contains(b,x)==(o=="BAND")))r.push_back(x);if(o=="BOR"||o=="XOR")for(auto&x:b->a())if(!contains(a,x))r.push_back(x);return arr(r,"set");}if(o=="+"&&a->k()=="string"&&b->k()=="string")return text(a->s()+b->s());if(o=="+"&&a->k()=="lst"&&b->k()=="lst"){auto x=a->a();x.insert(x.end(),b->a().begin(),b->a().end());return arr(x);}if(o=="*"&&(a->k()=="string"||a->k()=="lst")&&b->k()=="int"){auto n=small(b);if(a->k()=="string"){string r;for(long long j=0;j<n;j++)r+=a->s();return text(r);}A r;for(long long j=0;j<n;j++)r.insert(r.end(),a->a().begin(),a->a().end());return arr(r);}if(a->is_integer()&&b->is_integer()){
#if defined(__GNUC__) || defined(__clang__)
if(a->type_id==LVSId::SmallInt&&b->type_id==LVSId::SmallInt){int64_t x=a->small_value(),y=b->small_value(),r=0;if(o=="+"&&!__builtin_add_overflow(x,y,&r))return integer_small(r);if(o=="-"&&!__builtin_sub_overflow(x,y,&r))return integer_small(r);if(o=="*"&&!__builtin_mul_overflow(x,y,&r))return integer_small(r);}
#endif
cpp_int x=a->i(),y=b->i();if(o=="+")return integer(x+y);if(o=="-")return integer(x-y);if(o=="*")return integer(x*y);if(o=="BAND")return integer(x&y);if(o=="BOR")return integer(x|y);if(o=="XOR")return integer(x^y);if(o=="LSHIFT"||o=="RSHIFT"){if(y<0||y>numeric_limits<unsigned>::max())throw Error("invalid shift");unsigned n=y.convert_to<unsigned>();if(o=="LSHIFT")return integer(x<<n);return integer(x>>n);}if(o=="/%"||o=="%"){if(y==0)throw Error("ZeroDivisionError: division by zero");cpp_int q=x/y,r=x%y;if(r!=0&&((r<0)!=(y<0))){q--;r+=y;}return integer(o=="/%"?q:r);}if(o=="**"&&y>=0){cpp_int r=1;while(y!=0){if((y&1)!=0)r*=x;y>>=1;if(y!=0)x*=x;}return integer(r);}}
if(a->k()=="complex"||b->k()=="complex"){auto x=a->k()=="complex"?a->z():complex<double>(real(a)),y=b->k()=="complex"?b->z():complex<double>(real(b));auto r=val("complex");if(o=="+")r->z()=x+y;else if(o=="-")r->z()=x-y;else if(o=="*")r->z()=x*y;else if(o=="/"){if(y==complex<double>())throw Error("ZeroDivisionError");r->z()=x/y;}else if(o=="**")r->z()=pow(x,y);else throw Error("unsupported complex operator");return r;}
double x=real(a),y=real(b);if(o=="+")return num(x+y);if(o=="-")return num(x-y);if(o=="*")return num(x*y);if(o=="**")return num(pow(x,y));if(o=="/"||o=="/%"||o=="%"){if(y==0)throw Error("ZeroDivisionError: division by zero");if(o=="/")return num(x/y);if(o=="/%")return num(floor(x/y));return num(x-floor(x/y)*y);}throw Error("unknown operator "+o);}
struct Binding{V v;string type;bool constant=false,tmp=false;};struct Scope:enable_shared_from_this<Scope>{S parent_;S& parent(){return parent_;}weak_ptr<Scope> root;map<string,Binding> data;function<void(string)> resolver;Scope(S p=nullptr):parent_(p){if(p)root=p->root;}S owner(string n){if(data.count(n))return shared_from_this();if(resolver){resolver(n);if(data.count(n))return shared_from_this();}if(parent_)return parent_->owner(n);throw Error("undefined name "+n);}Binding& binding(const string& n){auto i=data.find(n);if(i!=data.end())return i->second;if(resolver){resolver(n);i=data.find(n);if(i!=data.end())return i->second;}if(parent_)return parent_->binding(n);throw Error("undefined name "+n);}V get(const string& n){auto v=binding(n).v;if(v->type_id==LVSId::Unset)throw Error("uninitialized variable "+n);return v;}void cleanup(){for(auto it=data.begin();it!=data.end();)if(it->second.tmp)it=data.erase(it);else ++it;}};
S scope(S p=nullptr){auto s=make_shared<Scope>(p);if(!p)s->root=s;return s;}bool has(const vector<string>& a,const string& x){return find(a.begin(),a.end(),x)!=a.end();}string dtype(const vector<string>& a){for(auto&t:a)if(t!="const"&&t!="tmp"&&t!="global")return t;return "any";} string typenamev(V v){if(v->k()=="instance")return v->s();if(v->k()=="web_element"||v->k()=="native"||v->k()=="function"||v->k()=="class"||v->k()=="enumval"||v->k()=="module")return "any";return v->k();}
V check(V v,string t){
    auto sep=t.find(':');
    if(sep!=string::npos){
        string kind=t.substr(0,sep),element=t.substr(sep+1);
        if(v->k()=="unset")return v;
        if(v->k()!=kind)throw Error("expected "+kind+", got "+v->k());
        V result;
        if(kind=="lst"){
            auto typed=dynamic_cast<const LVSTypedList*>(v.get());
            if(typed&&typed->element_type==element){for(const auto& item:v->a())check(item,element);return v;}
            result=make_shared<LVSTypedList>(element);
        }else if(kind=="set"){
            auto typed=dynamic_cast<const LVSTypedSet*>(v.get());
            if(typed&&typed->element_type==element){for(const auto& item:v->a())check(item,element);return v;}
            result=make_shared<LVSTypedSet>(element);
        }else if(kind=="tuple"){
            auto typed=dynamic_cast<const LVSTypedTuple*>(v.get());
            auto items=clvs_sequence(v);
            if(typed&&typed->element_type==element){for(const auto& item:items)check(item,element);return v;}
            A checked;checked.reserve(items.size());
            for(const auto& item:items)checked.push_back(check(item,element));
            return make_shared<LVSFixedTypedTuple>(element,std::move(checked));
        }else throw Error("unknown collection type "+kind);
        result->a().reserve(v->a().size());
        for(const auto& item:v->a()){
            auto checked=check(item,element);
            if(kind=="set")clvs_set_add(result,checked);else result->a().push_back(checked);
        }
        return result;
    }if(t=="VOID")t="void";if(t=="str")t="string";if(v->k()=="unset"||t=="any")return v;if(t=="float"&&v->k()=="int")return num(real(v));if(t=="byte"&&v->k()=="int"&&v->i()>=0&&v->i()<=255)return v;if(t=="char"&&v->k()=="string"&&iterable(v).size()==1)return v;if(v->k()=="instance"){for(auto c=v->parent();c;c=c->parent())if(c->s()==t)return v;}if(t==v->k())return v;throw Error("expected "+t+", got "+v->k());}
inline V list_element(V list,V value){
    auto typed=dynamic_cast<const LVSTypedList*>(list.get());
    if(typed)return check(value,typed->element_type);
    auto typed_set=dynamic_cast<const LVSTypedSet*>(list.get());
    return typed_set?check(value,typed_set->element_type):value;
}
void declare(S s,string n,string t,V v,bool constant=false,bool tmp=false){if(s->data.count(n))throw Error("already declared: "+n);s->data[n]={check(v,t),t,constant,tmp};}void put(S s,const string& n,V v){auto&b=s->binding(n);if(b.constant)throw Error("Cannot modify constant "+n);b.v=check(v,b.type);}struct Jump{string k,target;V v;};struct Exit{int code;};
string readfile(fs::path p){ifstream f(p,ios::binary);if(!f)throw Error("cannot open "+p.string());string r((istreambuf_iterator<char>(f)),{});if(r.compare(0,3,"\xef\xbb\xbf")==0)r.erase(0,3);return r;}
