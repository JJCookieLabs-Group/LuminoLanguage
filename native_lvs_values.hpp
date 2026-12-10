#pragma once
// Shared runtime objects: one tag and only the fields used by that type.
using LVSId=lumino_lvs::TypeID;
using LVSDictEntries=vector<pair<V,V>>;
using LVSNativeFn=function<V(A)>;
namespace lvm {struct Function;}
using LVMFunction=shared_ptr<lvm::Function>;
struct Value {
    const LVSId type_id;
    explicit Value(LVSId id):type_id(id){}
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
template<class T,LVSId ID> struct LVSObject:Value {
    LVSObject():Value(ID){}
    V clone() const override {return make_shared<T>(static_cast<const T&>(*this));}
};
struct LVSVoid:LVSObject<LVSVoid,LVSId::Void> {


};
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
    string s_={};
    string& s() override {return s_;}
    string label() const override {return s_;}
};
struct LVSBool:LVSObject<LVSBool,LVSId::Bool> {
    bool b_=false;
    bool& b() override {return b_;}
};
struct LVSList:LVSObject<LVSList,LVSId::List> {
    A a_={};
    A& a() override {return a_;}
};
// A constrained list extends the existing list layout, leaving existing LVS and plugin ABI intact.
struct LVSTypedList:LVSList {
    const string element_type;
    explicit LVSTypedList(string t):element_type(std::move(t)){}
    V clone() const override {return make_shared<LVSTypedList>(*this);}
};
struct LVSTuple:LVSObject<LVSTuple,LVSId::Tuple> {
    A a_={};
    A& a() override {return a_;}
};
// Keep the old public SDK types and virtual interface unchanged.
struct CLVSHashIndex {
    unordered_multimap<size_t,size_t> entries;
    size_t size=0;
    bool valid=false,scalar_only=true;
    void invalidate(){valid=false;}
};
struct LVSSet:LVSObject<LVSSet,LVSId::Set> {
    A a_={};
    A& a() override {return a_;}
};
struct LVSIndexedSet:LVSSet {
    CLVSHashIndex index;
    A& a() override {index.invalidate();return a_;}
    V clone() const override {auto r=make_shared<LVSIndexedSet>();r->a_=a_;return r;}
};
struct LVSTypedSet:LVSIndexedSet {
    const string element_type;
    explicit LVSTypedSet(string t):element_type(std::move(t)){}
    V clone() const override {auto r=make_shared<LVSTypedSet>(element_type);r->a_=a_;return r;}
};
struct LVSTypedTuple:LVSTuple {
    const string element_type;
    explicit LVSTypedTuple(string t):element_type(std::move(t)){}
    V clone() const override {return make_shared<LVSTypedTuple>(*this);}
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
    V clone() const override{return make_shared<LVSFixedTuple>(view(a_).copy());}
};
struct LVSFixedTypedTuple:LVSTypedTuple,CLVSFixedTupleStorage {
    LVSFixedTypedTuple(string element,A items={}):LVSTypedTuple(std::move(element)),CLVSFixedTupleStorage(std::move(items)){}
    A& a() override{return materialize(a_);}
    V clone() const override{return make_shared<LVSFixedTypedTuple>(element_type,view(a_).copy());}
};
inline CLVSSequenceView clvs_sequence(const V& v){
    if(v->type_id==LVSId::Tuple){
        if(auto p=dynamic_cast<const LVSFixedTuple*>(v.get()))return p->view(p->a_);
        if(auto p=dynamic_cast<const LVSFixedTypedTuple*>(v.get()))return p->view(p->a_);
    }
    const auto& a=v->a();return {a.data(),a.size()};
}
struct LVSBytes:LVSObject<LVSBytes,LVSId::Bytes> {
    A a_={};
    A& a() override {return a_;}
};
struct LVSDict:LVSObject<LVSDict,LVSId::Dict> {
    LVSDictEntries dict_={};
    LVSDictEntries& dict() override {return dict_;}
};
struct LVSIndexedDict:LVSDict {
    CLVSHashIndex index;
    LVSDictEntries& dict() override {index.invalidate();return dict_;}
    V clone() const override {auto r=make_shared<LVSIndexedDict>();r->dict_=dict_;return r;}
};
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
    if(k=="void")return make_shared<LVSVoid>();
    if(k=="int")return make_shared<LVSSmallInt>();
    if(k=="float")return make_shared<LVSFloat>();
    if(k=="string")return make_shared<LVSString>();
    if(k=="bool")return make_shared<LVSBool>();
    if(k=="lst")return make_shared<LVSList>();
    if(k=="tuple")return make_shared<LVSFixedTuple>();
    if(k=="set")return make_shared<LVSIndexedSet>();
    if(k=="bytes")return make_shared<LVSBytes>();
    if(k=="dct")return make_shared<LVSIndexedDict>();
    if(k=="complex")return make_shared<LVSComplex>();
    if(k=="native")return make_shared<LVSNative>();
    if(k=="function")return make_shared<LVSFunction>();
    if(k=="class")return make_shared<LVSClass>();
    if(k=="instance")return make_shared<LVSInstance>();
    if(k=="module")return make_shared<LVSModule>();
    if(k=="enum")return make_shared<LVSEnum>();
    if(k=="enumval")return make_shared<LVSEnumValue>();
    if(k=="unset")return make_shared<LVSUnset>();
    if(k=="named")return make_shared<LVSNamed>();
    if(k=="smanip_view")return make_shared<LVSStringView>();
    if(k=="web_callback")return make_shared<LVSWebCallback>();
    if(k=="web_element")return make_shared<LVSWebElement>();
    throw Error("unknown LVS type "+k);
}
inline V integer_small(int64_t i){auto v=make_shared<LVSSmallInt>();v->value_=i;return v;}
inline V integer(cpp_int i){
    if(i>=INT64_MIN&&i<=INT64_MAX)return integer_small(i.convert_to<int64_t>());
    auto v=make_shared<LVSBigInt>();v->value_=std::move(i);return v;
}
inline V num(double d){auto v=make_shared<LVSFloat>();v->d_=d;return v;}
inline V make_lumino_bool(bool b){auto v=make_shared<LVSBool>();v->b_=b;return v;}
inline V text(string s){auto v=make_shared<LVSString>();v->s_=std::move(s);return v;}
inline V arr(A a={},string k="lst"){if(k=="tuple")return make_shared<LVSFixedTuple>(std::move(a));auto v=val(k);v->a()=std::move(a);return v;}
inline V native(LVSNativeFn f){auto v=make_shared<LVSNative>();v->fn_=std::move(f);return v;}
inline V enum_value(string s,uint64_t i){auto v=make_shared<LVSEnumValue>();v->s_=std::move(s);v->value_=i;return v;}
