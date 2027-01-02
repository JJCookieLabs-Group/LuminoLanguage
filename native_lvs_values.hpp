#pragma once
// Shared runtime objects: one tag and only the fields used by that type.
using LVSId=lumino_lvs::TypeID;
using LVSDictEntries=vector<pair<V,V>>;
using LVSNativeFn=function<V(A)>;
namespace lvm {struct Function;}
using LVMFunction=shared_ptr<lvm::Function>;
struct Value {
    const LVSId type_id;
    explicit Value(LVSId id):type_id(id){adaptive_counts::add(adaptive_counts::values);}
    Value(const Value& other):type_id(other.type_id){adaptive_counts::add(adaptive_counts::values);}
    virtual ~Value()=default;
    virtual V clone() const=0;
    const string& k() const {
        static const string names[]={"void","int","int","float","string","bool","lst","tuple","set","bytes","dct","complex","native","function","class","instance","module","enum","enumval","unset","named","smanip_view","web_callback","web_element"};
        return names[static_cast<unsigned>(type_id)];
    }
    bool is_integer() const {return type_id==LVSId::SmallInt||type_id==LVSId::BigInt;}
    bool has_sequence() const {switch(type_id){case LVSId::List:case LVSId::Tuple:case LVSId::Set:case LVSId::Bytes:case LVSId::Named:case LVSId::WebCallback:case LVSId::WebElement:return true;default:return false;}}
    virtual cpp_int i() const {throw Error("expected integer storage");}
    virtual int64_t small_value() const {throw Error("expected small integer storage");}
    virtual string label() const {return "";}
    virtual string& s(){throw Error("invalid LVS field: s for "+k());}
    // Internal const access never exposes a mutable buffer. The old SDK
    // accessor is still available and detaches before returning a reference.
    virtual const string& sread() const{return const_cast<Value*>(this)->s();}
    virtual double& d(){throw Error("invalid LVS field: d for "+k());}
    virtual bool& b(){throw Error("invalid LVS field: b for "+k());}
    virtual A& a(){throw Error("invalid LVS field: a for "+k());}
    virtual LVSDictEntries& dict(){throw Error("invalid LVS field: dict for "+k());}
    virtual S& scope(){throw Error("invalid LVS field: scope for "+k());}
    virtual string& module_path(){throw Error("invalid LVS field: module_path for "+k());}
    virtual bool& native_path(){throw Error("invalid LVS field: native_path for "+k());}
    virtual LVMFunction& bytecode(){throw Error("invalid LVS field: bytecode for "+k());}
    virtual V& parent(){throw Error("invalid LVS field: parent for "+k());}
    virtual LVSNativeFn& fn(){throw Error("invalid LVS field: fn for "+k());}
    virtual complex<double>& z(){throw Error("invalid LVS field: z for "+k());}
    virtual bool& ready(){throw Error("invalid LVS field: ready for "+k());}
};
// Weak registry, no extra strong references and no changes to the LVS ABI.
inline thread_local vector<weak_ptr<Value>> lvs_gc_values;
inline thread_local bool lvs_gc_enabled=false;
inline thread_local size_t lvs_gc_debt=0;
inline thread_local size_t lvs_gc_threshold=2048;
template<class T> shared_ptr<T> gc_track_value(shared_ptr<T> v){
    if(lvs_gc_enabled){switch(v->type_id){
    case LVSId::List:case LVSId::Tuple:case LVSId::Dict:case LVSId::Set:
    case LVSId::Function:case LVSId::Class:case LVSId::Instance:case LVSId::Module:case LVSId::Enum:
    case LVSId::Named:case LVSId::StringView:case LVSId::WebCallback:case LVSId::WebElement:
        lvs_gc_values.emplace_back(v);++lvs_gc_debt;break;
    default:break;
    }}return v;
}
template<class T,class... Args> shared_ptr<T> profiled_make_value(Args&&... args){
    auto result=make_shared<T>(std::forward<Args>(args)...);
    adaptive_counts::allocation(static_cast<unsigned>(result->type_id),sizeof(T));
    return result;
}
template<class T,class... Args> shared_ptr<T> gc_make(Args&&... args){
    return gc_track_value(profiled_make_value<T>(std::forward<Args>(args)...));
}
template<class T,LVSId ID> struct LVSObject:Value {
    LVSObject():Value(ID){}
    V clone() const override {return gc_make<T>(static_cast<const T&>(*this));}
};
struct LVSVoid:LVSObject<LVSVoid,LVSId::Void> {};
struct LVSSmallInt:LVSObject<LVSSmallInt,LVSId::SmallInt> {
    int64_t value_=0;

    cpp_int i() const override {return cpp_int(value_);}
    int64_t small_value() const override {return value_;}
};
struct LVSBigInt:LVSObject<LVSBigInt,LVSId::BigInt> {
    cpp_int value_=0;

    cpp_int i() const override {return cpp_int(value_);}
};
struct LVSFloat:LVSObject<LVSFloat,LVSId::Float> {
    double d_=0;
    double& d() override {return d_;}
};
struct LVSString:LVSObject<LVSString,LVSId::String> {
private:
    string s_={};
    // For ordinary strings the inline value remains authoritative; a snapshot
    // may cache one immutable copy. Frozen wrappers read only the backing.
    // Keep the source inline string intact (a C++ const reference may exist).
    mutable shared_ptr<const string> backing_;
    bool frozen_=false,escaped_=false;
public:
    LVSString()=default;
    explicit LVSString(string value):s_(std::move(value)){}
    explicit LVSString(shared_ptr<const string> backing):backing_(std::move(backing)),frozen_(true){}
    const string& sread() const override{return frozen_?*backing_:s_;}
    shared_ptr<const string> snapshot_payload() const{
        if(frozen_)return backing_;
        // A caller can retain string& indefinitely. Never trust a cached copy
        // after the legacy accessor has exposed it.
        if(escaped_)return make_shared<const string>(s_);
        if(!backing_)backing_=make_shared<const string>(s_);
        return backing_;
    }
    const void* shared_payload() const{return backing_.get();}
    bool frozen() const{return frozen_;}
    bool mutable_escaped() const{return escaped_;}
    string& s() override {
        if(frozen_){s_=*backing_;frozen_=false;}
        backing_.reset();escaped_=true;return s_;
    }
    void append(const string& suffix){
        if(suffix.size()<=numeric_limits<size_t>::max()-sread().size())multitasks_impl::memory_preflight(sread().size()+suffix.size());
        if(frozen_){string value=*backing_;value.append(suffix);s_=std::move(value);frozen_=false;}
        else s_.append(suffix);
        backing_.reset();
    }
    V clone() const override{
        // SSO-sized strings are cheaper to copy than to allocate a backing.
        if(!frozen_&&s_.size()<256)return profiled_make_value<LVSString>(s_);
        return profiled_make_value<LVSString>(snapshot_payload());
    }
    string label() const override {return sread();}
};
inline void clvs_append_string(const V& v,const string& suffix){
    static_cast<LVSString&>(*v).append(suffix);
}
struct LVSBool:LVSObject<LVSBool,LVSId::Bool> {
    bool b_=false;
    bool& b() override {return b_;}
};
// A flat snapshot owns only immutable scalar data, never a Value pointer.
// Nested containers and shared scalar wrappers stay on the graph-copy path.
struct CLVSFlatAtom {
    LVSId type=LVSId::Void;
    variant<monostate,int64_t,cpp_int,double,bool,complex<double>,string,shared_ptr<const string>> payload;
    static bool eligible(const V& v){
        if(!v||v.use_count()!=1)return false;
        switch(v->type_id){
        case LVSId::Void:case LVSId::Unset:case LVSId::SmallInt:case LVSId::BigInt:
        case LVSId::Float:case LVSId::String:case LVSId::Bool:case LVSId::Complex:return true;
        default:return false;
        }
    }
    static CLVSFlatAtom freeze(const V& v){
        CLVSFlatAtom out;out.type=v->type_id;
        switch(out.type){
        case LVSId::Void:case LVSId::Unset:break;
        case LVSId::SmallInt:out.payload=v->small_value();break;
        case LVSId::BigInt:out.payload=v->i();break;
        case LVSId::Float:out.payload=v->d();break;
        case LVSId::Bool:out.payload=v->b();break;
        case LVSId::Complex:out.payload=v->z();break;
        case LVSId::String:
            if(v->sread().size()<256)out.payload=v->sread();
            else out.payload=static_cast<const LVSString&>(*v).snapshot_payload();
            break;
        default:throw Error("invalid flat COW atom");
        }
        return out;
    }
    static bool same_double(double a,double b){return a==b&&(a!=0.0||std::signbit(a)==std::signbit(b));}
    bool matches(const V& v) const{
        if(!v||v->type_id!=type)return false;
        switch(type){
        case LVSId::Void:case LVSId::Unset:return true;
        case LVSId::SmallInt:return get<int64_t>(payload)==v->small_value();
        case LVSId::BigInt:return get<cpp_int>(payload)==v->i();
        case LVSId::Float:return same_double(get<double>(payload),v->d());
        case LVSId::Bool:return get<bool>(payload)==v->b();
        case LVSId::Complex:{auto a=get<complex<double>>(payload),b=v->z();return same_double(a.real(),b.real())&&same_double(a.imag(),b.imag());}
        case LVSId::String:
            if(auto p=get_if<shared_ptr<const string>>(&payload))return **p==v->sread();
            return get<string>(payload)==v->sread();
        default:return false;
        }
    }
    V thaw() const;
};
struct CLVSFlatPayload {
    vector<CLVSFlatAtom> atoms;
    // Dictionary keys are at even offsets; set keys at each offset. The
    // immutable index is constructed once with the normal Lumino key hash.
    unordered_multimap<size_t,size_t> index;
    bool indexed=false;
};
struct CLVSFlatStorage {
    shared_ptr<const CLVSFlatPayload> backing;
    bool frozen=false;
    void reset(){backing.reset();frozen=false;}
    A& expose(A& items){
        if(frozen){
            multitasks_impl::memory_preflight(backing->atoms.size(),sizeof(V));
            A local;local.reserve(backing->atoms.size());
            for(const auto& atom:backing->atoms)local.push_back(atom.thaw());
            items=std::move(local);
        }
        reset();return items;
    }
    LVSDictEntries& expose(LVSDictEntries& entries){
        if(frozen){
            multitasks_impl::memory_preflight(backing->atoms.size(),sizeof(V));
            LVSDictEntries local;local.reserve(backing->atoms.size()/2);
            for(size_t i=0;i<backing->atoms.size();i+=2)
                local.emplace_back(backing->atoms[i].thaw(),backing->atoms[i+1].thaw());
            entries=std::move(local);
        }
        reset();return entries;
    }
};
struct LVSList:LVSObject<LVSList,LVSId::List> {
    A a_={};
    CLVSFlatStorage flat;
    A& a() override {return flat.expose(a_);}
    // The ordinary language/SDK shallow-copy operation shares local boxed
    // children. DataCopy has its own flat snapshot fast path.
    V clone() const override {
        if(flat.frozen)const_cast<LVSList*>(this)->a();
        auto r=gc_make<LVSList>(*this);r->flat.reset();return r;
    }
};
// A constrained list extends the existing list layout, leaving existing LVS and plugin ABI intact.
struct LVSTypedList:LVSList {
    const string element_type;
    explicit LVSTypedList(string t):element_type(std::move(t)){}
    V clone() const override {if(flat.frozen)const_cast<LVSTypedList*>(this)->a();auto r=gc_make<LVSTypedList>(*this);r->flat.reset();return r;}
};
inline V integer_small(int64_t i);
// Exact signed integer storage with a compact common case. A snapshot shares
// immutable data until a mutation detaches it; ordinary aliases still share
// their LVS list object and see the same mutations.
struct CLVSIntBuffer {
    using Narrow=vector<int32_t>;using Wide=vector<int64_t>;
    // Arithmetic runs (including repeats) are exact; mutation that breaks the
    // pattern falls back to the same packed vectors, never silently truncates.
    struct Run {int64_t first=0,step=0;size_t length=0;};
    using Calc=__int128_t;
    using Data=std::variant<Run,Narrow,Wide>;
    shared_ptr<Data> data=make_shared<Data>(Run{});
    static bool fits(int64_t v){return v>=INT32_MIN&&v<=INT32_MAX;}
    static bool fits64(Calc v){return v>=INT64_MIN&&v<=INT64_MAX;}
    static Calc at(const Run& r,size_t i){return Calc(r.first)+Calc(r.step)*Calc(i);}
    CLVSIntBuffer()=default;
    explicit CLVSIntBuffer(Wide items){
        Run r{};
        if(!items.empty()){r.first=items[0];r.length=items.size();}
        Calc step=items.size()>1?Calc(items[1])-items[0]:0;
        bool arithmetic=fits64(step);
        if(arithmetic){
            r.step=static_cast<int64_t>(step);
            for(size_t i=2;i<items.size();++i)if(at(r,i)!=items[i]){arithmetic=false;break;}
        }
        if(arithmetic){data=make_shared<Data>(r);}
        else if(all_of(items.begin(),items.end(),fits)){
            Narrow a;a.reserve(items.size());for(auto x:items)a.push_back(static_cast<int32_t>(x));
            data=make_shared<Data>(std::move(a));
        }else data=make_shared<Data>(std::move(items));
    }
    void detach(){if(data.use_count()!=1)data=make_shared<Data>(*data);}
    size_t size()const{if(auto r=std::get_if<Run>(data.get()))return r->length;if(auto a=std::get_if<Narrow>(data.get()))return a->size();return std::get<Wide>(*data).size();}
    bool empty()const{return size()==0;}
    int64_t get(size_t i)const{if(auto r=std::get_if<Run>(data.get()))return static_cast<int64_t>(at(*r,i));if(auto a=std::get_if<Narrow>(data.get()))return (*a)[i];return std::get<Wide>(*data)[i];}
    void expand(int64_t v,bool additional){
        const auto r=std::get<Run>(*data);const auto n=r.length;
        const size_t reserve=n+static_cast<size_t>(additional);
        multitasks_impl::memory_preflight(reserve,sizeof(int32_t));
        if(!n||(fits(r.first)&&fits(static_cast<int64_t>(at(r,n-1)))&&fits(v))){
            Narrow next;next.reserve(reserve);for(size_t i=0;i<n;++i)next.push_back(static_cast<int32_t>(at(r,i)));*data=std::move(next);
        }else{
            Wide next;next.reserve(reserve);for(size_t i=0;i<n;++i)next.push_back(static_cast<int64_t>(at(r,i)));*data=std::move(next);
        }
    }
    void promote(){
        auto& old=std::get<Narrow>(*data);Wide next;next.reserve(old.size()+1);
        next.insert(next.end(),old.begin(),old.end());*data=std::move(next);
    }
    void push_back(int64_t v){
        // A shared vector must detach, but copying its exact size and then
        // growing by 2x briefly retains three buffers (original, copy, growth).
        // Build the detached vector with append headroom in a single allocation.
        if(data.use_count()!=1){
            auto append_shared=[&](const auto& old,auto next){
                const size_t n=old.size();
                const size_t spare=n<16384?max<size_t>(1,n):n/8+1;
                if(n>=next.max_size())throw Error("list too large");
                const size_t capacity=n+min(spare,next.max_size()-n);
                multitasks_impl::memory_preflight(capacity,sizeof(typename decltype(next)::value_type));
                next.reserve(capacity);next.insert(next.end(),old.begin(),old.end());next.push_back(static_cast<typename decltype(next)::value_type>(v));
                data=make_shared<Data>(std::move(next));
            };
            if(auto a=std::get_if<Narrow>(data.get())){if(fits(v))append_shared(*a,Narrow{});else append_shared(*a,Wide{});return;}
            if(auto a=std::get_if<Wide>(data.get())){append_shared(*a,Wide{});return;}
            data=make_shared<Data>(*data);
        }
        if(auto r=std::get_if<Run>(data.get())){
            if(r->length==0){r->first=v;r->length=1;return;}
            if(r->length==1){Calc step=Calc(v)-r->first;if(fits64(step)){r->step=static_cast<int64_t>(step);r->length=2;return;}}
            else if(at(*r,r->length)==v){if(r->length==numeric_limits<size_t>::max())throw Error("list too large");++r->length;return;}
            expand(v,true);
        }
        if(auto a=std::get_if<Narrow>(data.get())){
            if(fits(v)){a->push_back(static_cast<int32_t>(v));return;}promote();
        }
        std::get<Wide>(*data).push_back(v);
    }
    void set(size_t i,int64_t v){
        if(get(i)==v)return;
        detach();
        if(std::holds_alternative<Run>(*data))expand(v,false);
        if(auto a=std::get_if<Narrow>(data.get())){
            if(fits(v)){(*a)[i]=static_cast<int32_t>(v);return;}promote();
        }
        std::get<Wide>(*data)[i]=v;
    }
    static constexpr size_t not_found=numeric_limits<size_t>::max();
    size_t find_index(int64_t v)const{
        if(auto r=std::get_if<Run>(data.get())){
            if(!r->length)return not_found;
            if(!r->step)return r->first==v?0:not_found;
            Calc diff=Calc(v)-r->first,step=r->step;
            if(diff%step)return not_found;
            Calc i=diff/step;
            return i>=0&&i<Calc(r->length)?static_cast<size_t>(i):not_found;
        }
        if(auto a=std::get_if<Narrow>(data.get())){
            if(!fits(v))return not_found;
            auto it=std::find(a->begin(),a->end(),static_cast<int32_t>(v));
            return it==a->end()?not_found:static_cast<size_t>(it-a->begin());
        }
        const auto& a=std::get<Wide>(*data);auto it=std::find(a.begin(),a.end(),v);
        return it==a.end()?not_found:static_cast<size_t>(it-a.begin());
    }
    bool contains(int64_t v)const{return find_index(v)!=not_found;}
    size_t count(int64_t v)const{
        if(auto r=std::get_if<Run>(data.get())){
            if(!r->length)return 0;
            if(!r->step)return r->first==v?r->length:0;
            return find_index(v)!=not_found;
        }
        if(auto a=std::get_if<Narrow>(data.get()))
            return fits(v)?static_cast<size_t>(std::count(a->begin(),a->end(),static_cast<int32_t>(v))):0;
        const auto& a=std::get<Wide>(*data);return static_cast<size_t>(std::count(a.begin(),a.end(),v));
    }
    void reverse(){
        if(size()<2)return;
        if(auto r=std::get_if<Run>(data.get());r&&!r->step)return;
        detach();
        if(auto r=std::get_if<Run>(data.get())){
            if(r->step!=INT64_MIN){r->first=static_cast<int64_t>(at(*r,r->length-1));r->step=-r->step;return;}
            expand(r->first,false);
        }
        if(auto a=std::get_if<Narrow>(data.get()))std::reverse(a->begin(),a->end());
        else {auto& w=std::get<Wide>(*data);std::reverse(w.begin(),w.end());}
    }
    void clear(){
        if(!std::holds_alternative<Run>(*data)||!empty())data=make_shared<Data>(Run{});
    }
    void release_drained(){
        // Retaining a large, entirely drained stack pins capacity needlessly.
        // Small reusable vectors keep their capacity and hot-path behavior.
        if(auto a=std::get_if<Narrow>(data.get());a&&a->empty()&&a->capacity()>=16384)*data=Run{};
        else if(auto a=std::get_if<Wide>(data.get());a&&a->empty()&&a->capacity()>=16384)*data=Run{};
    }
    int64_t pop_back(){
        if(empty())throw Error("IndexError: index out of bounds");
        detach();
        if(auto r=std::get_if<Run>(data.get())){
            auto value=static_cast<int64_t>(at(*r,r->length-1));
            if(--r->length==0)*r=Run{};return value;
        }
        if(auto a=std::get_if<Narrow>(data.get())){auto value=a->back();a->pop_back();if(a->empty()&&a->capacity()>=16384)*data=Run{};return value;}
        auto& a=std::get<Wide>(*data);auto value=a.back();a.pop_back();if(a.empty()&&a.capacity()>=16384)*data=Run{};return value;
    }
    int64_t erase_at(size_t i){
        if(i>=size())throw Error("IndexError: index out of bounds");
        int64_t result=get(i);detach();
        if(auto r=std::get_if<Run>(data.get())){
            if(r->length==1){*r=Run{};return result;}
            if(!r->step||i==r->length-1){--r->length;return result;}
            if(i==0){r->first=static_cast<int64_t>(at(*r,1));--r->length;return result;}
            expand(r->first,false);
        }
        if(auto a=std::get_if<Narrow>(data.get()))a->erase(a->begin()+i);
        else{auto& w=std::get<Wide>(*data);w.erase(w.begin()+i);}
        if(empty())release_drained();
        return result;
    }
    void sort(){
        detach();
        if(auto r=std::get_if<Run>(data.get())){
            if(r->length<2||r->step>=0)return;
            if(r->step!=INT64_MIN){r->first=static_cast<int64_t>(at(*r,r->length-1));r->step=-r->step;return;}
            expand(r->first,false);
        }
        if(auto a=std::get_if<Narrow>(data.get()))std::sort(a->begin(),a->end());else{auto& w=std::get<Wide>(*data);std::sort(w.begin(),w.end());}
    }
    bool narrow_values()const{
        if(std::holds_alternative<Narrow>(*data))return true;
        if(auto r=std::get_if<Run>(data.get()))return !r->length||(fits(r->first)&&fits(static_cast<int64_t>(at(*r,r->length-1))));
        return false;
    }
    template<class Vector> void append_values(Vector& out)const{
        if(auto a=std::get_if<Narrow>(data.get()))out.insert(out.end(),a->begin(),a->end());
        else if(auto a=std::get_if<Wide>(data.get()))out.insert(out.end(),a->begin(),a->end());
        else {const auto& r=std::get<Run>(*data);for(size_t i=0;i<r.length;++i)out.push_back(static_cast<typename Vector::value_type>(at(r,i)));}
    }
    CLVSIntBuffer repeated(size_t count)const{
        if(!count||empty())return {};
        if(count==1)return *this;
        const auto n=size()*count; // caller has checked the logical list length
        CLVSIntBuffer result;
        if(auto r=std::get_if<Run>(data.get());r&&(r->length==1||!r->step)){
            *result.data=Run{r->first,0,n};return result;
        }
        auto fill=[&](auto out){out.reserve(n);for(size_t i=0;i<count;++i)append_values(out);*result.data=std::move(out);};
        if(narrow_values())fill(Narrow{});else fill(Wide{});
        return result;
    }
    CLVSIntBuffer joined(const CLVSIntBuffer& other)const{
        if(empty())return other;if(other.empty())return *this;
        const auto n=size()+other.size(); // caller has checked the logical list length
        CLVSIntBuffer result;
        if(auto a=std::get_if<Run>(data.get()))if(auto b=std::get_if<Run>(other.data.get())){
            const Calc step=a->length>1?Calc(a->step):Calc(b->first)-a->first;
            if(fits64(step)&&(b->length==1||b->step==step)&&Calc(a->first)+step*a->length==b->first){
                *result.data=Run{a->first,static_cast<int64_t>(step),n};return result;
            }
        }
        auto fill=[&](auto out){multitasks_impl::memory_preflight(n,sizeof(typename decltype(out)::value_type));out.reserve(n);append_values(out);other.append_values(out);*result.data=std::move(out);};
        if(narrow_values()&&other.narrow_values())fill(Narrow{});else fill(Wide{});
        return result;
    }
    Wide copy_ints()const{
        if(auto r=std::get_if<Run>(data.get())){Wide a;a.reserve(r->length);for(size_t i=0;i<r->length;++i)a.push_back(static_cast<int64_t>(at(*r,i)));return a;}
        if(auto a=std::get_if<Narrow>(data.get()))return Wide(a->begin(),a->end());return std::get<Wide>(*data);
    }
    void release(){data.reset();}
};
struct CLVSNativeIntListStorage {
    CLVSIntBuffer native_values;
    bool packed=true;
    explicit CLVSNativeIntListStorage(vector<int64_t> items={}):native_values(std::move(items)){}
    explicit CLVSNativeIntListStorage(const CLVSIntBuffer& items):native_values(items){}
    A& materialize(A& a){if(packed){A result;result.reserve(native_values.size());for(size_t i=0;i<native_values.size();++i)result.push_back(integer_small(native_values.get(i)));a=std::move(result);native_values.release();packed=false;}return a;}
};
struct LVSCompactIntList:LVSList,CLVSNativeIntListStorage {
    explicit LVSCompactIntList(vector<int64_t> items={}):CLVSNativeIntListStorage(std::move(items)){}
    explicit LVSCompactIntList(const CLVSIntBuffer& items):CLVSNativeIntListStorage(items){}
    A& a() override{materialize(a_);return LVSList::a();}
    V clone() const override{return gc_make<LVSCompactIntList>(*this);}
};
struct LVSCompactTypedIntList:LVSTypedList,CLVSNativeIntListStorage {
    explicit LVSCompactTypedIntList(vector<int64_t> items={}):LVSTypedList("int"),CLVSNativeIntListStorage(std::move(items)){}
    explicit LVSCompactTypedIntList(const CLVSIntBuffer& items):LVSTypedList("int"),CLVSNativeIntListStorage(items){}
    A& a() override{materialize(a_);return LVSList::a();}
    V clone() const override{return gc_make<LVSCompactTypedIntList>(*this);}
};
// Experimental compact storage for explicitly typed numeric lists. The legacy
// mutable vector interface remains authoritative after materialization. Values
// returned to language/native callers are still boxed; no escaping raw refs.
struct LVSCompactScalarList:LVSTypedList {
    using Data=variant<vector<double>,vector<uint8_t>>;
    Data values;
    bool packed=true;
    // One fast weak reference, and a sparse map only for escaping aliases.
    // Weak boxes do not own language objects. Bound the number of retained
    // control blocks; dense outward aliases promote to ordinary LVS storage.
    size_t last=SIZE_MAX;
    weak_ptr<Value> last_value;
    unordered_map<size_t,weak_ptr<Value>> aliases;
    size_t prune_at=64;
    explicit LVSCompactScalarList(const string& type):LVSTypedList(type){if(type=="bool")values=vector<uint8_t>{};}
    size_t size() const{return visit([](const auto& a){return a.size();},values);}
    size_t bytes() const{return visit([](const auto& a){return a.capacity()*sizeof(typename decay_t<decltype(a)>::value_type);},values)+aliases.size()*64+aliases.bucket_count()*sizeof(void*);}
    bool accepts(const V& v)const{return element_type=="float"?v->type_id==LVSId::Float:v->type_id==LVSId::Bool;}
    V existing(size_t i)const{if(last==i)if(auto v=last_value.lock())return v;if(!aliases.empty())if(auto a=aliases.find(i);a!=aliases.end())return a->second.lock();return {};}
    V box(size_t i)const{
        if(auto v=existing(i))return v;
        if(auto a=get_if<vector<double>>(&values)){auto v=profiled_make_value<LVSFloat>();v->d_=a->at(i);return v;}
        auto v=profiled_make_value<LVSBool>();v->b_=get<vector<uint8_t>>(values).at(i)!=0;return v;
    }
    void forget(size_t i){if(last==i){last=SIZE_MAX;last_value.reset();}if(!aliases.empty())aliases.erase(i);}
    void clear_aliases(){last=SIZE_MAX;last_value.reset();unordered_map<size_t,weak_ptr<Value>>().swap(aliases);prune_at=64;}
    bool live_aliases()const{if(!last_value.expired())return true;for(const auto& [i,v]:aliases)if(!v.expired())return true;return false;}
    V read(size_t i){
        if(auto v=existing(i))return v;
        if(last!=SIZE_MAX&&!last_value.expired()){
            if(aliases.size()>=prune_at){
                std::erase_if(aliases,[](const auto& entry){return entry.second.expired();});
                if(aliases.size()>=4096)return a().at(i);
                prune_at=max<size_t>(64,2*aliases.size()+1);
            }
            multitasks_impl::memory_preflight(64);aliases.insert_or_assign(last,last_value);
        }
        auto v=box(i);if(!aliases.empty())aliases.erase(i);last=i;last_value=v;return v;
    }
    void append(const V& v){
        if(auto a=get_if<vector<double>>(&values)){if(a->size()==a->capacity())multitasks_impl::memory_preflight(a->size()+1,sizeof(double)*2);a->push_back(v->d());}
        else{auto& b=get<vector<uint8_t>>(values);if(b.size()==b.capacity())multitasks_impl::memory_preflight(b.size()+1,2);b.push_back(v->b());}
    }
    void set(size_t i,const V& v){if(auto a=get_if<vector<double>>(&values))a->at(i)=v->d();else get<vector<uint8_t>>(values).at(i)=v->b();forget(i);}
    V erase_at(size_t i){
        if(i+1==size()){auto v=box(i);visit([](auto& a){a.pop_back();},values);forget(i);return v;}
        if(live_aliases()){auto& a=this->a();auto v=a.at(i);a.erase(a.begin()+i);return v;}
        clear_aliases();auto v=box(i);visit([&](auto& a){a.erase(a.begin()+i);},values);return v;
    }
    void clear(){visit([](auto& a){a.clear();},values);clear_aliases();}
    void reverse(){if(live_aliases()){auto& a=this->a();std::reverse(a.begin(),a.end());return;}clear_aliases();visit([](auto& a){std::reverse(a.begin(),a.end());},values);}
    A& a() override{
        if(packed){multitasks_impl::memory_preflight(size(),sizeof(V)); A local;local.reserve(size());
            for(size_t i=0;i<size();++i)local.push_back(box(i));
            a_=std::move(local);values=vector<double>{};clear_aliases();packed=false;}
        return LVSList::a();
    }
    V clone() const override{
        if(packed&&!live_aliases()){multitasks_impl::memory_preflight(bytes());auto r=gc_make<LVSCompactScalarList>(element_type);r->values=values;return r;}
        if(packed)const_cast<LVSCompactScalarList*>(this)->a();return LVSTypedList::clone();
    }
};
inline LVSCompactScalarList* clvs_scalar_list(const V& v){if(!v||v->type_id!=LVSId::List)return nullptr;auto p=dynamic_cast<LVSCompactScalarList*>(v.get());return p&&p->packed?p:nullptr;}
struct LVSTuple:LVSObject<LVSTuple,LVSId::Tuple> {
    A a_={};
    A& a() override {return a_;}
};
// Keep the old public SDK types and virtual interface unchanged.
struct CLVSHashIndex {
    unordered_multimap<size_t,size_t> entries;
    size_t size=0;
    bool valid=false,scalar_only=true;
    struct Slot {size_t hash=0,position=static_cast<size_t>(-1);};
    vector<Slot> flat;
    static constexpr size_t empty_slot=static_cast<size_t>(-1);
    static size_t mixed(size_t h){
        // Avalanche hash bits so powers of two and IEEE numeric keys distribute.
        uint64_t x=h;x^=x>>30;x*=UINT64_C(0xbf58476d1ce4e5b9);x^=x>>27;x*=UINT64_C(0x94d049bb133111eb);x^=x>>31;return static_cast<size_t>(x);
    }
    void add_slot(size_t h,size_t pos){size_t i=mixed(h)&(flat.size()-1);while(flat[i].position!=empty_slot)i=(i+1)&(flat.size()-1);flat[i]={h,pos};}
    void reset(size_t n){size_t cap=16;while(cap/2<n){if(cap>numeric_limits<size_t>::max()/2)throw Error("CLVS hash table too large");cap*=2;}flat.assign(cap,Slot{});}
    void append(size_t h,size_t pos){if(flat.empty())reset(1);if(pos>=flat.size()/2){auto old=std::move(flat);reset(pos+1);for(auto& x:old)if(x.position!=empty_slot)add_slot(x.hash,x.position);}add_slot(h,pos);}
    template<class Match> size_t find(size_t h,Match match) const {
        if(flat.empty())return empty_slot;size_t i=mixed(h)&(flat.size()-1),best=empty_slot;
        while(flat[i].position!=empty_slot){const auto& x=flat[i];if(x.hash==h&&x.position<best&&match(x.position))best=x.position;i=(i+1)&(flat.size()-1);}return best;
    }
    void invalidate(){valid=false;}
};
struct LVSSet:LVSObject<LVSSet,LVSId::Set> {
    A a_={};
    CLVSFlatStorage flat;
    A& a() override {return flat.expose(a_);}
    V clone() const override {if(flat.frozen)const_cast<LVSSet*>(this)->a();auto r=gc_make<LVSSet>(*this);r->flat.reset();return r;}
};
struct LVSIndexedSet:LVSSet {
    CLVSHashIndex index;
    A& a() override {index.invalidate();return LVSSet::a();}
    V clone() const override {if(flat.frozen)const_cast<LVSIndexedSet*>(this)->a();auto r=gc_make<LVSIndexedSet>();r->a_=a_;return r;}
};
struct LVSTypedSet:LVSIndexedSet {
    const string element_type;
    explicit LVSTypedSet(string t):element_type(std::move(t)){}
    V clone() const override {if(flat.frozen)const_cast<LVSTypedSet*>(this)->a();auto r=gc_make<LVSTypedSet>(element_type);r->a_=a_;return r;}
};
struct LVSTypedTuple:LVSTuple {
    const string element_type;
    explicit LVSTypedTuple(string t):element_type(std::move(t)){}
    V clone() const override {return gc_make<LVSTypedTuple>(*this);}
};
// A tuple has a fixed-sized C++ array. Preserve the existing SDK base
// classes and their virtual a() interface; only a caller explicitly asking
// for a mutable legacy vector promotes the object to that representation.
struct CLVSSequenceView {
    const V* ptr=nullptr;
    size_t count=0;
    size_t size() const{return count;}
    bool empty() const{return count==0;}
    const V* begin() const{return ptr;}
    const V* end() const{return count?ptr+count:ptr;}
    const V& operator[](size_t i) const{return ptr[i];}
    const V& at(size_t i) const{if(i>=count)throw out_of_range("tuple index");return ptr[i];}
    A copy() const{if(!count)return {};return A(begin(),end());}
};
struct CLVSFixedTupleStorage {
    size_t length=0;
    unique_ptr<V[]> data;
    bool legacy=false;
    explicit CLVSFixedTupleStorage(A items={}):length(items.size()),data(length?make_unique<V[]>(length):nullptr){
        for(size_t i=0;i<length;++i)data[i]=std::move(items[i]);
    }
    CLVSSequenceView view(const A& fallback) const{
        return legacy?CLVSSequenceView{fallback.data(),fallback.size()}:CLVSSequenceView{data.get(),length};
    }
    A& materialize(A& fallback){
        if(!legacy){
            A tmp;
            tmp.reserve(length);
            for(size_t i=0;i<length;++i)tmp.push_back(std::move(data[i]));
            fallback=std::move(tmp);data.reset();legacy=true;
        }
        return fallback;
    }
};
struct LVSFixedTuple:LVSTuple,CLVSFixedTupleStorage {
    explicit LVSFixedTuple(A items={}):CLVSFixedTupleStorage(std::move(items)){}
    A& a() override{return materialize(a_);}
    V clone() const override{return gc_make<LVSFixedTuple>(view(a_).copy());}
};
struct LVSFixedTypedTuple:LVSTypedTuple,CLVSFixedTupleStorage {
    LVSFixedTypedTuple(string element,A items={}):LVSTypedTuple(std::move(element)),CLVSFixedTupleStorage(std::move(items)){}
    A& a() override{return materialize(a_);}
    V clone() const override{return gc_make<LVSFixedTypedTuple>(element_type,view(a_).copy());}
};
struct CLVSNativeIntTupleStorage {
    size_t native_length=0;
    CLVSIntBuffer native_values;
    bool packed=true;
    explicit CLVSNativeIntTupleStorage(const vector<int64_t>& items):native_length(items.size()),native_values(items){}
    explicit CLVSNativeIntTupleStorage(const CLVSIntBuffer& items):native_length(items.size()),native_values(items){}
    vector<int64_t> copy_ints() const{return native_values.copy_ints();}
    void materialize_fixed(CLVSFixedTupleStorage& base){if(!packed)return;auto a=native_length?make_unique<V[]>(native_length):nullptr;for(size_t i=0;i<native_length;++i)a[i]=integer_small(native_values.get(i));base.length=native_length;base.data=std::move(a);native_values.release();packed=false;}
};
struct LVSCompactIntTuple:LVSFixedTuple,CLVSNativeIntTupleStorage {
    explicit LVSCompactIntTuple(const vector<int64_t>& items):LVSFixedTuple(),CLVSNativeIntTupleStorage(items){}
    explicit LVSCompactIntTuple(const CLVSIntBuffer& items):LVSFixedTuple(),CLVSNativeIntTupleStorage(items){}
    A& a() override{materialize_fixed(*this);return LVSFixedTuple::a();}
    V clone() const override{if(packed)return gc_make<LVSCompactIntTuple>(native_values);return LVSFixedTuple::clone();}
};
struct LVSCompactTypedIntTuple:LVSFixedTypedTuple,CLVSNativeIntTupleStorage {
    explicit LVSCompactTypedIntTuple(const vector<int64_t>& items):LVSFixedTypedTuple("int"),CLVSNativeIntTupleStorage(items){}
    explicit LVSCompactTypedIntTuple(const CLVSIntBuffer& items):LVSFixedTypedTuple("int"),CLVSNativeIntTupleStorage(items){}
    A& a() override{materialize_fixed(*this);return LVSFixedTypedTuple::a();}
    V clone() const override{if(packed)return gc_make<LVSCompactTypedIntTuple>(native_values);return LVSFixedTypedTuple::clone();}
};
inline CLVSNativeIntListStorage* clvs_native_list(const V& v){if(!v||v->type_id!=LVSId::List)return nullptr;if(auto p=dynamic_cast<LVSCompactIntList*>(v.get());p&&p->packed)return p;if(auto p=dynamic_cast<LVSCompactTypedIntList*>(v.get());p&&p->packed)return p;return nullptr;}
inline CLVSNativeIntTupleStorage* clvs_native_tuple(const V& v){if(!v||v->type_id!=LVSId::Tuple)return nullptr;if(auto p=dynamic_cast<LVSCompactIntTuple*>(v.get());p&&p->packed)return p;if(auto p=dynamic_cast<LVSCompactTypedIntTuple*>(v.get());p&&p->packed)return p;return nullptr;}
inline CLVSSequenceView clvs_sequence(const V& v){
    if(v->type_id==LVSId::Tuple){
        if(auto p=dynamic_cast<LVSCompactIntTuple*>(v.get()))p->materialize_fixed(*p);
        if(auto p=dynamic_cast<LVSCompactTypedIntTuple*>(v.get()))p->materialize_fixed(*p);
        if(auto p=dynamic_cast<const LVSFixedTuple*>(v.get()))return p->view(p->a_);
        if(auto p=dynamic_cast<const LVSFixedTypedTuple*>(v.get()))return p->view(p->a_);
    }
    const auto& a=v->a();return {a.data(),a.size()};
}
struct LVSBytes:LVSObject<LVSBytes,LVSId::Bytes> {
    A a_={};
    A& a() override {return a_;}
};
// Native byte payload. Keep the existing LVSBytes base layout and virtual
// SDK accessor: legacy consumers materialize once, then own authoritative
// boxed storage. Native producers and read-only fast paths stay packed.
struct LVSCompactBytes final:LVSBytes {
    vector<unsigned char> data;
    bool packed=true;
    explicit LVSCompactBytes(vector<unsigned char> items):data(std::move(items)){}
    A& a() override {
        if(packed){
            multitasks_impl::memory_preflight(data.size(),sizeof(V)+sizeof(LVSSmallInt)+16);
            A items;items.reserve(data.size());
            for(auto x:data)items.push_back(integer_small(x));
            a_=std::move(items);vector<unsigned char>().swap(data);packed=false;
        }
        return a_;
    }
    V clone() const override {
        if(packed){multitasks_impl::memory_preflight(data.size());return profiled_make_value<LVSCompactBytes>(data);}
        auto result=profiled_make_value<LVSBytes>();result->a_=a_;return result;
    }
};
inline const vector<unsigned char>* clvs_native_bytes(const V& v){
    if(!v||v->type_id!=LVSId::Bytes)return nullptr;
    if(auto p=dynamic_cast<const LVSCompactBytes*>(v.get());p&&p->packed)return &p->data;
    return nullptr;
}
inline V packed_bytes(vector<unsigned char> data){
    multitasks_impl::memory_preflight(data.size());
    return profiled_make_value<LVSCompactBytes>(std::move(data));
}

struct LVSDict:LVSObject<LVSDict,LVSId::Dict> {
    LVSDictEntries dict_={};
    CLVSFlatStorage flat;
    LVSDictEntries& dict() override {return flat.expose(dict_);}
    V clone() const override {if(flat.frozen)const_cast<LVSDict*>(this)->dict();auto r=gc_make<LVSDict>(*this);r->flat.reset();return r;}
};
struct LVSIndexedDict:LVSDict {
    CLVSHashIndex index;
    LVSDictEntries& dict() override {index.invalidate();return LVSDict::dict();}
    V clone() const override {if(flat.frozen)const_cast<LVSIndexedDict*>(this)->dict();auto r=gc_make<LVSIndexedDict>();r->dict_=dict_;return r;}
};
// Small-integer dictionary/set payloads remain unboxed until a generic
// operation needs the legacy vector. The old SDK virtual interface survives.
inline V integer_small(int64_t i);
// ADT: direct integer values for dense nonnegative keys; retain insertion
// order independently for find(), iteration and generic SDK materialization.
struct CLVSPackedIntTable {
    bool packed=true;
    struct Storage {
        vector<pair<int64_t,int64_t>> native_items;
        CLVSHashIndex native_index;
        bool dense_mode=true;
        vector<int64_t> dense_values;
        vector<uint64_t> occupied;
        vector<uint32_t> order;
        vector<uint32_t> positions; // allocated only if insertion order is nonsequential
        bool sequential=true;
    };
    shared_ptr<Storage> data=make_shared<Storage>();
    void detach(){if(data.use_count()!=1)data=make_shared<Storage>(*data);}
    size_t count() const{return data->dense_mode?(data->sequential?data->dense_values.size():data->order.size()):data->native_items.size();}
    bool has_dense(int64_t key) const {
        auto k=static_cast<uint64_t>(key);
        if(data->sequential)return k<data->dense_values.size(); // implicit keys [0,count)
        return k<data->dense_values.size()&&(data->occupied[k>>6]&(UINT64_C(1)<<(k&63)));
    }
    size_t locate(int64_t key){
        if(data->dense_mode){
            if(!has_dense(key))return CLVSHashIndex::empty_slot;
            if(data->sequential)return static_cast<size_t>(key);
            return data->positions[static_cast<size_t>(key)];
        }
        if(!data->native_index.valid){detach();data->native_index.reset(data->native_items.size());for(size_t i=0;i<data->native_items.size();++i)data->native_index.add_slot(hash<int64_t>{}(data->native_items[i].first),i);data->native_index.valid=true;}
        return data->native_index.find(hash<int64_t>{}(key),[&](size_t i){return data->native_items[i].first==key;});
    }
    bool contains_key(int64_t key){return data->dense_mode?has_dense(key):locate(key)!=CLVSHashIndex::empty_slot;}
    const int64_t* read_ptr(int64_t key){
        if(data->dense_mode)return has_dense(key)?&data->dense_values[static_cast<size_t>(key)]:nullptr;
        auto pos=locate(key);return pos==CLVSHashIndex::empty_slot?nullptr:&data->native_items[pos].second;
    }
    bool get(int64_t key,int64_t& value){auto p=read_ptr(key);if(!p)return false;value=*p;return true;}
    int64_t* value_ptr(int64_t key){
        if(!read_ptr(key))return nullptr;
        detach();return const_cast<int64_t*>(read_ptr(key));
    }
private:
    void clear_dense(){vector<int64_t>().swap(data->dense_values);vector<uint64_t>().swap(data->occupied);vector<uint32_t>().swap(data->order);vector<uint32_t>().swap(data->positions);}
    void sparse(){
        vector<pair<int64_t,int64_t>> items;items.reserve(count());
        if(data->sequential){for(size_t k=0;k<data->dense_values.size();++k)items.emplace_back(static_cast<int64_t>(k),data->dense_values[k]);}
        else for(auto k:data->order)items.emplace_back(k,data->dense_values[k]);
        data->native_items=std::move(items);data->dense_mode=false;clear_dense();data->native_index.invalidate();
    }
    // Dense consecutive keys need only the values vector. Materialize the
    // insertion order and occupancy exactly once, before the first hole.
    void expand_dense_metadata(){
        size_t n=data->dense_values.size();
        vector<uint32_t> new_order(n),new_positions(n);
        vector<uint64_t> new_occupied((n+63)/64,~UINT64_C(0));
        if(n%64)new_occupied.back()=(UINT64_C(1)<<(n%64))-1;
        for(size_t j=0;j<n;++j)new_order[j]=new_positions[j]=static_cast<uint32_t>(j);
        data->order.swap(new_order);data->positions.swap(new_positions);data->occupied.swap(new_occupied);data->sequential=false;
    }
public:
    void put(int64_t key,int64_t value){
        detach();
        if(data->dense_mode){
            auto k=static_cast<uint64_t>(key);
            auto n=count();
            if(data->sequential){
                if(k<n){data->dense_values[k]=value;return;}
                if(k==n&&k<1048576){data->dense_values.push_back(value);return;}
            }
            if(k>=1048576||k>max<size_t>(1024,n*4+4))sparse();
            else {
                if(data->sequential)expand_dense_metadata();
                if(k>=data->dense_values.size()){
                    size_t cap=max<size_t>(16,data->dense_values.size());while(cap<=k)cap=min<size_t>(1048576,cap*2);
                    data->occupied.resize((cap+63)/64,0);data->positions.resize(cap);data->dense_values.resize(cap,0);
                }
                auto& bits=data->occupied[k>>6];auto bit=UINT64_C(1)<<(k&63);
                if(!(bits&bit)){
                    auto pos=static_cast<uint32_t>(data->order.size());data->order.push_back(static_cast<uint32_t>(k));
                    data->positions[k]=pos;bits|=bit;
                }
                data->dense_values[k]=value;return;
            }
        }
        size_t pos=locate(key);if(pos!=CLVSHashIndex::empty_slot){data->native_items[pos].second=value;return;}
        pos=data->native_items.size();data->native_items.emplace_back(key,value);
        try{data->native_index.append(hash<int64_t>{}(key),pos);}catch(...){data->native_items.pop_back();data->native_index.invalidate();throw;}
    }
    // Keep packed dictionaries packed after ordinary read-only collection operations.
    template<class Visitor> void visit_ordered(Visitor visit)const{
        if(data->dense_mode){
            if(data->sequential){for(size_t k=0;k<data->dense_values.size();++k)visit(static_cast<int64_t>(k),data->dense_values[k]);}
            else for(auto k:data->order)visit(static_cast<int64_t>(k),data->dense_values[k]);
        }else for(const auto& item:data->native_items)visit(item.first,item.second);
    }
    void clear_packed(){if(count())data=make_shared<Storage>();}
    bool erase_key(int64_t key,int64_t& value){
        if(!data->dense_mode){
            size_t pos=CLVSHashIndex::empty_slot;
            if(data->native_index.valid)pos=locate(key);
            else for(size_t j=0;j<data->native_items.size();++j)if(data->native_items[j].first==key){pos=j;break;}
            if(pos==CLVSHashIndex::empty_slot)return false;
            value=data->native_items[pos].second;detach();
            data->native_items.erase(data->native_items.begin()+pos);data->native_index.invalidate();return true;
        }
        if(!get(key,value))return false;
        detach();
        if(data->dense_mode){
            const auto k=static_cast<size_t>(key);
            if(data->sequential&&k+1==data->dense_values.size()){data->dense_values.pop_back();return true;}
            if(data->sequential)expand_dense_metadata();
            auto pos=data->positions[k];
            data->order.erase(data->order.begin()+pos);
            data->occupied[k>>6]&=~(UINT64_C(1)<<(k&63));
            for(size_t j=pos;j<data->order.size();++j)data->positions[data->order[j]]=static_cast<uint32_t>(j);
            return true;
        }
        return false;
    }
    // Ordered snapshot without materializing boxed values or detaching COW.
    vector<int64_t> copy_keys() const{
        vector<int64_t> keys;keys.reserve(count());
        if(data->dense_mode){
            if(data->sequential){for(size_t k=0;k<data->dense_values.size();++k)keys.push_back(static_cast<int64_t>(k));}
            else for(auto k:data->order)keys.push_back(k);
        }else for(const auto& item:data->native_items)keys.push_back(item.first);
        return keys;
    }
    void release(){data.reset();packed=false;}
    void to_set(A& target){if(!packed)return;A a;a.reserve(count());if(data->dense_mode){if(data->sequential){for(size_t k=0;k<data->dense_values.size();++k)a.push_back(integer_small(k));}else for(auto k:data->order)a.push_back(integer_small(k));}else{for(auto& item:data->native_items)a.push_back(integer_small(item.first));}target=std::move(a);release();}
    void to_dict(LVSDictEntries& target){if(!packed)return;LVSDictEntries a;a.reserve(count());if(data->dense_mode){if(data->sequential){for(size_t k=0;k<data->dense_values.size();++k)a.emplace_back(integer_small(k),integer_small(data->dense_values[k]));}else for(auto k:data->order)a.emplace_back(integer_small(k),integer_small(data->dense_values[k]));}else{for(auto& item:data->native_items)a.emplace_back(integer_small(item.first),integer_small(item.second));}target=std::move(a);release();}
};
struct LVSCompactIntDict:LVSIndexedDict,CLVSPackedIntTable {
    LVSDictEntries& legacy_entries(){if(packed){to_dict(dict_);index.invalidate();}return flat.expose(dict_);}
    LVSDictEntries& dict() override{index.invalidate();return legacy_entries();}
    V clone() const override{return gc_make<LVSCompactIntDict>(*this);}
};
struct LVSCompactIntSet:LVSIndexedSet,CLVSPackedIntTable {
    A& legacy_entries(){if(packed){to_set(a_);index.invalidate();}return flat.expose(a_);}
    A& a() override{index.invalidate();return legacy_entries();}
    V clone() const override{return gc_make<LVSCompactIntSet>(*this);}
};
struct LVSCompactTypedIntSet:LVSTypedSet,CLVSPackedIntTable {
    LVSCompactTypedIntSet():LVSTypedSet("int"){}
    A& legacy_entries(){if(packed){to_set(a_);index.invalidate();}return flat.expose(a_);}
    A& a() override{index.invalidate();return legacy_entries();}
    V clone() const override{return gc_make<LVSCompactTypedIntSet>(*this);}
};
inline CLVSPackedIntTable* clvs_native_table(const V& v){
    if(!v)return nullptr;
    if(v->type_id==LVSId::Dict){
        if(auto p=dynamic_cast<LVSCompactIntDict*>(v.get());p&&p->packed)return p;
    }else if(v->type_id==LVSId::Set){
        if(auto p=dynamic_cast<LVSCompactIntSet*>(v.get());p&&p->packed)return p;
        if(auto p=dynamic_cast<LVSCompactTypedIntSet*>(v.get());p&&p->packed)return p;
    }
    return nullptr;
}
inline CLVSFlatStorage* clvs_flat_storage(const V& v){
    if(v->type_id==LVSId::List)return &static_cast<LVSList&>(*v).flat;
    if(v->type_id==LVSId::Set)return &static_cast<LVSSet&>(*v).flat;
    if(v->type_id==LVSId::Dict)return &static_cast<LVSDict&>(*v).flat;
    return nullptr;
}
inline const CLVSFlatPayload* clvs_frozen_flat(const V& v){
    auto p=clvs_flat_storage(v);return p&&p->frozen?p->backing.get():nullptr;
}
inline size_t clvs_collection_size(const V& v){
    if(v->type_id==LVSId::Bytes)if(auto p=clvs_native_bytes(v))return p->size();
    if(auto p=clvs_frozen_flat(v))return p->atoms.size()/(v->type_id==LVSId::Dict?2:1);
    if(v->type_id==LVSId::List){if(auto p=clvs_native_list(v))return p->native_values.size();if(auto p=clvs_scalar_list(v))return p->size();}
    if(v->type_id==LVSId::Tuple)if(auto p=clvs_native_tuple(v))return p->native_length;
    if(v->type_id==LVSId::Dict){if(auto p=dynamic_cast<LVSCompactIntDict*>(v.get());p&&p->packed)return p->count();return v->dict().size();}
    if(v->type_id==LVSId::Set){if(auto p=dynamic_cast<LVSCompactIntSet*>(v.get());p&&p->packed)return p->count();if(auto p=dynamic_cast<LVSCompactTypedIntSet*>(v.get());p&&p->packed)return p->count();}
    return clvs_sequence(v).size();
}
struct LVSComplex:LVSObject<LVSComplex,LVSId::Complex> {
    complex<double> z_={};
    complex<double>& z() override {return z_;}
};
struct LVSNative:LVSObject<LVSNative,LVSId::Native> {
    LVSNativeFn fn_={};
    LVSNativeFn& fn() override {return fn_;}
};
struct LVSFunction:LVSObject<LVSFunction,LVSId::Function> {
    string s_={};
    S scope_={};
    LVMFunction bytecode_={};
    V parent_={};
    string& s() override {return s_;}
    S& scope() override {return scope_;}
    LVMFunction& bytecode() override {return bytecode_;}
    V& parent() override {return parent_;}
    string label() const override {return s_;}
};
struct LVSClass:LVSObject<LVSClass,LVSId::Class> {
    string s_={};
    S scope_={};
    LVMFunction bytecode_={};
    V parent_={};
    string& s() override {return s_;}
    S& scope() override {return scope_;}
    LVMFunction& bytecode() override {return bytecode_;}
    V& parent() override {return parent_;}
    string label() const override {return s_;}
};
struct LVSInstance:LVSObject<LVSInstance,LVSId::Instance> {
    string s_={};
    S scope_={};
    V parent_={};
    string& s() override {return s_;}
    S& scope() override {return scope_;}
    V& parent() override {return parent_;}
    string label() const override {return s_;}
};
struct LVSModule:LVSObject<LVSModule,LVSId::Module> {
    string s_={};
    S scope_={};
    string module_path_={};
    bool native_path_=false;
    bool ready_=false;
    string& s() override {return s_;}
    S& scope() override {return scope_;}
    string& module_path() override {return module_path_;}
    bool& native_path() override {return native_path_;}
    bool& ready() override {return ready_;}
    string label() const override {return s_;}
};
struct LVSEnum:LVSObject<LVSEnum,LVSId::Enum> {
    S scope_={};
    S& scope() override {return scope_;}
};
struct LVSEnumValue:LVSObject<LVSEnumValue,LVSId::EnumValue> {
    string s_={};
    uint64_t value_=0;
    string& s() override {return s_;}
    string label() const override {return s_;}
    cpp_int i() const override {return cpp_int(value_);}
};
struct LVSUnset:LVSObject<LVSUnset,LVSId::Unset> {


};
struct LVSNamed:LVSObject<LVSNamed,LVSId::Named> {
    string s_={};
    A a_={};
    string& s() override {return s_;}
    A& a() override {return a_;}
    string label() const override {return s_;}
};
struct LVSStringView:LVSObject<LVSStringView,LVSId::StringView> {
    V parent_={};
    V& parent() override {return parent_;}
};
struct LVSWebCallback:LVSObject<LVSWebCallback,LVSId::WebCallback> {
    V parent_={};
    A a_={};
    V& parent() override {return parent_;}
    A& a() override {return a_;}
};
struct LVSWebElement:LVSObject<LVSWebElement,LVSId::WebElement> {
    string s_={};
    S scope_={};
    A a_={};
    bool b_=false;
    string& s() override {return s_;}
    S& scope() override {return scope_;}
    A& a() override {return a_;}
    bool& b() override {return b_;}
    string label() const override {return s_;}
};
inline V val(string k="void"){
    if(k=="void")return profiled_make_value<LVSVoid>();
    if(k=="int")return profiled_make_value<LVSSmallInt>();
    if(k=="float")return profiled_make_value<LVSFloat>();
    if(k=="string")return profiled_make_value<LVSString>();
    if(k=="bool")return profiled_make_value<LVSBool>();
    if(k=="lst")return gc_make<LVSList>();
    if(k=="tuple")return gc_make<LVSFixedTuple>();
    if(k=="set")return gc_make<LVSCompactIntSet>();
    if(k=="bytes")return profiled_make_value<LVSBytes>();
    if(k=="dct")return gc_make<LVSCompactIntDict>();
    if(k=="complex")return profiled_make_value<LVSComplex>();
    if(k=="native")return profiled_make_value<LVSNative>();
    if(k=="function")return gc_make<LVSFunction>();
    if(k=="class")return gc_make<LVSClass>();
    if(k=="instance")return gc_make<LVSInstance>();
    if(k=="module")return gc_make<LVSModule>();
    if(k=="enum")return gc_make<LVSEnum>();
    if(k=="enumval")return profiled_make_value<LVSEnumValue>();
    if(k=="unset")return profiled_make_value<LVSUnset>();
    if(k=="named")return gc_make<LVSNamed>();
    if(k=="smanip_view")return gc_make<LVSStringView>();
    if(k=="web_callback")return gc_make<LVSWebCallback>();
    if(k=="web_element")return gc_make<LVSWebElement>();
    throw Error("unknown LVS type "+k);
}
inline V integer_small(int64_t i){auto v=profiled_make_value<LVSSmallInt>();v->value_=i;return v;}
inline V integer(cpp_int i){
    if(i>=INT64_MIN&&i<=INT64_MAX)return integer_small(i.convert_to<int64_t>());
    auto v=profiled_make_value<LVSBigInt>();v->value_=std::move(i);return v;
}
inline V num(double d){auto v=profiled_make_value<LVSFloat>();v->d_=d;return v;}
inline V make_lumino_bool(bool b){auto v=profiled_make_value<LVSBool>();v->b_=b;return v;}
inline V text(string s){multitasks_impl::memory_preflight(s.size());return profiled_make_value<LVSString>(std::move(s));}
inline V arr(A a={},string k="lst"){if(k=="tuple")return gc_make<LVSFixedTuple>(std::move(a));auto v=val(k);v->a()=std::move(a);return v;}
inline V native(LVSNativeFn f){auto v=profiled_make_value<LVSNative>();v->fn_=std::move(f);return v;}
inline V enum_value(string s,uint64_t i){auto v=profiled_make_value<LVSEnumValue>();v->s_=std::move(s);v->value_=i;return v;}


inline V CLVSFlatAtom::thaw() const{
    switch(type){
    case LVSId::Void:return val();
    case LVSId::Unset:return val("unset");
    case LVSId::SmallInt:return integer_small(get<int64_t>(payload));
    case LVSId::BigInt:return integer(get<cpp_int>(payload));
    case LVSId::Float:return num(get<double>(payload));
    case LVSId::Bool:return make_lumino_bool(get<bool>(payload));
    case LVSId::Complex:{auto v=val("complex");v->z()=get<complex<double>>(payload);return v;}
    case LVSId::String:
        if(auto p=get_if<shared_ptr<const string>>(&payload))return profiled_make_value<LVSString>(*p);
        return text(get<string>(payload));
    default:throw Error("invalid frozen scalar");
    }
}
