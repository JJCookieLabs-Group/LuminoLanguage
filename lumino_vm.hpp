#include "task_control.hpp"
#pragma once
// LumVM typed register compiler for eligible side-effect-free loops and conditional blocks.
#include "native_lvs.hpp"
namespace lumino_vm {
#if defined(__GNUC__) && !defined(__clang__)
#define LUMINO_HOT __attribute__((optimize("O3")))
#else
#define LUMINO_HOT
#endif
inline bool enabled(){const char* e=std::getenv("LUMINO_VM");return !e||string(e)!="0";}
// Detached specialization recipe. Constructed at the source compilation boundary.
struct Recipe;using R=shared_ptr<Recipe>;
struct Recipe {string kind,t,u;vector<R> children;vector<string> names;int line=0;const string& k() const{return kind;}const vector<R>& a() const{return children;}};
inline R recipe(N n){
    if(!n)return nullptr;auto r=make_shared<Recipe>();r->kind=n->k();r->t=n->t;r->u=n->u;r->names=n->names;r->line=n->line;
    for(auto& child:n->a())r->children.push_back(recipe(child));return r;
}
struct InlineFunction{bool direct_allowed=false;vector<string> params;vector<R> defaults;vector<pair<string,R>> prefix;R expression,condition,alternate;string effect_field,effect_operator;};
using InlineLookup=function<shared_ptr<const InlineFunction>(const V&)>;
using MathUnary=double(*)(double);
inline MathUnary math_unary(const string& name){
    static const map<string,MathUnary> functions={{"sqrt",std::sqrt},{"cbrt",std::cbrt},{"sin",std::sin},{"cos",std::cos},{"tan",std::tan},{"asin",std::asin},{"acos",std::acos},{"atan",std::atan},{"sinh",std::sinh},{"cosh",std::cosh},{"tanh",std::tanh},{"asinh",std::asinh},{"acosh",std::acosh},{"atanh",std::atanh},{"log2",std::log2},{"log10",std::log10},{"log1p",std::log1p},{"exp",std::exp},{"exp2",std::exp2},{"expm1",std::expm1},{"fabs",std::fabs},{"gamma",std::tgamma},{"lgamma",std::lgamma},{"erf",std::erf},{"erfc",std::erfc}};
    auto i=functions.find(name);return i==functions.end()?nullptr:i->second;
}
using Reg=lumino_lvs::IntRegister;
using StringReg=lumino_lvs::StringValue;
enum class Op:unsigned char {Move,Add,Sub,Mul,Less,LessEq,Greater,GreaterEq,Eq,Ne,Jump,Halt,StrMove,StrConcat,StrTrim,StrLTrim,StrRTrim,StrUpper,StrLower,StrCapitalize,StrSwapcase,StrReplace,StrFind,StrRFind,FloatMove,FloatAdd,FloatSub,FloatMul,FloatDiv,IntToFloat,FloatLess,FloatLessEq,FloatGreater,FloatGreaterEq,FloatEq,FloatNe,BoolMove,BoolNot,BoolFalseJump,BoolTrueJump,Mod,FloorDiv,BitAnd,BitOr,BitXor,AddJump,ListGetInt,ListAppendInt,ListSetInt,DictGetInt,DictSetInt,MathUnary,StrEq,StrNe,DictGetNumeric,DictSetNumeric,SetAddInt,SetContainsInt,SetNotContainsInt,StrLen,StrGetChar,ListGetString,ListAppendString,ListSetString,DictGetAddHint,DictGetAddStringHint,StrEncode64,StrEncode64Url,StrEncodeHex,ListGetAddHint,AddLoopLess,Nop,DictContainsInt,DictNotContainsInt,DictContainsString,DictNotContainsString,ListContainsInt,ListNotContainsInt,FloatNeg,MixedCompare,RatioII,RatioIF,RatioFI,StrClear,StrAppendInt,StrAppendFloat,StrAppendBool,ReturnValue,SetContainsString,SetNotContainsString,StrContains,StrNotContains,ListLen,ListPopInt,MulAddHint,MulAddModHint,AddModHint,PointerGetInt,PointerSetInt};
struct Instruction {
    Op op;uint32_t d,a,b,c;
    Instruction(Op op_,size_t d_=0,size_t a_=0,size_t b_=0,size_t c_=0):op(op_),d(static_cast<uint32_t>(d_)),a(static_cast<uint32_t>(a_)),b(static_cast<uint32_t>(b_)),c(static_cast<uint32_t>(c_)){
        if(d_>UINT32_MAX||a_>UINT32_MAX||b_>UINT32_MAX||c_>UINT32_MAX)throw Error("LumVM register program too large");
    }
};
struct TypedPopError:Error {
    int source_line;
    explicit TypedPopError(int line):Error("IndexError: index out of bounds"),source_line(line){}
};
struct Plan {
    S context;
    int source_line=0;
    struct LineScope{
        int& current;int previous;
        LineScope(int& value,int next):current(value),previous(value){if(next>0)current=next;}
        ~LineScope(){current=previous;}
    };
    vector<Instruction> code;
    V returned;
    // Pending jumps are attached to the nearest matching lexical loop.
    struct LoopControl {string kind;vector<size_t> breaks,continues;};
    vector<LoopControl> loop_controls;

    vector<Reg> regs;
    vector<Binding*> bindings;
    vector<unsigned char> dirty;
    map<string,size_t> slots;
    vector<StringReg> strings;
    vector<Binding*> string_bindings;
    vector<unsigned char> string_dirty;
    using StringIndex=CLVSStringIndex;
    vector<StringIndex> string_indexes;
    const StringIndex& string_index(size_t id){
        auto& index=string_indexes[id];index.build(strings[id].value);return index;
    }
    size_t string_length(size_t id){return string_indexes[id].size(strings[id].value);}
    void string_written(size_t id,size_t known=string::npos){multitasks_impl::memory_preflight(strings[id].value.size());string_dirty[id]=1;string_indexes[id].reset(known);}
    void string_ascii_appended(size_t id,size_t old_bytes){
        auto length=string_indexes[id].ascii_append_length(old_bytes,strings[id].value.size());
        string_written(id,length);
    }
    map<string,size_t> string_slots;
    vector<lumino_lvs::Float> floats;
    vector<Binding*> float_bindings;
    vector<unsigned char> float_dirty;
    map<string,size_t> float_slots;
    vector<lumino_lvs::Bool> bools;
    vector<Binding*> bool_bindings;
    vector<unsigned char> bool_dirty;
    map<string,size_t> bool_slots;
    vector<V> collections;
    vector<V> integer_pointers; // opaque systcm capabilities, never raw native addresses

    vector<CLVSPackedIntTable*> packed_tables;
    vector<CLVSNativeIntListStorage*> packed_lists;
    vector<CLVSNativeIntTupleStorage*> packed_tuples;
    vector<unsigned char> sequence_kinds; // 0 empty/unconstrained, 1 integer, 2 string
    map<string,size_t> collection_slots;
    // A lexical declaration hides every specialization of the outer name.
    // The hidden registers remain alive for captured bindings and for use
    // after the nested block. Only the name-to-register mapping changes.
    set<string> lexical_locals;
    struct LocalSlot {
        string name;
        bool was_local;
        vector<pair<map<string,size_t>*,size_t>> saved;
    };
#if defined(LUMINO_COMPACT_BUILD) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("Os")
#endif
    void hide_local(const string& name,vector<LocalSlot>& scope){
        LocalSlot local{name,lexical_locals.count(name)!=0,{}};
        for(auto* table:{&slots,&string_slots,&float_slots,&bool_slots,&collection_slots}){
            auto it=table->find(name);
            if(it!=table->end()){local.saved.emplace_back(table,it->second);table->erase(it);}
        }
        lexical_locals.insert(name);scope.push_back(std::move(local));
    }
    void restore_locals(vector<LocalSlot>& scope){
        for(auto it=scope.rbegin();it!=scope.rend();++it){
            for(auto* table:{&slots,&string_slots,&float_slots,&bool_slots,&collection_slots})table->erase(it->name);
            for(auto& saved:it->saved)saved.first->emplace(it->name,saved.second);
            if(!it->was_local)lexical_locals.erase(it->name);
        }
    }
    InlineLookup inline_lookup;
    const map<string,size_t>* inline_slots=nullptr;
    S inline_scope;
    vector<MathUnary> math_functions;
    bool smanip_ready;
    vector<size_t> nested_snapshot_sources;size_t snapshot_serial=0;
    MathUnary resolve_math(R n){
        if(!n||n->k()!="call"||n->a().size()!=2)return nullptr;
        auto f=n->a()[0];if(f->k()!="attr"||f->a().size()!=1||f->a()[0]->k()!="name")return nullptr;
        auto name=f->a()[0]->t;if(slots.count(name))return nullptr;
        auto b=lookup(name);if(!b||b->v->type_id!=LVSId::Module||b->v->sread()!="math"||!b->v->ready())return nullptr;
        auto s=b->v->scope();if(!s)return nullptr;auto i=s->data.find(f->t);
        if(i==s->data.end()||i->second.v->type_id!=LVSId::Native)return nullptr;
        return math_unary(f->t);
    }
    bool inline_call(R n,size_t& id){
        if(inline_slots||!inline_lookup||!n||n->k()!="call"||n->a().empty())return false;
        auto f=n->a()[0];if(f->k()!="name")return false;
        string name=f->t;vector<R> args;bool direct=name!="function";
        if(direct){args.assign(n->a().begin()+1,n->a().end());}
        else {
            name.clear();
            if(n->a().size()!=3||!string_literal(n->a()[1],name))return false;
            auto packed=n->a()[2];if(packed->k()!="tuple"&&packed->k()!="argpack")return false;
            args=packed->a();
        }
        if(slots.count(name)||string_slots.count(name))return false;
        auto b=lookup(name);if(!b||b->v->type_id!=LVSId::Function)return false;
        auto fn=inline_lookup(b->v);if(!fn||(direct&&!fn->direct_allowed)||!fn->effect_field.empty()||args.size()>fn->params.size())return false;
        map<string,size_t> locals;
        for(size_t j=0;j<args.size();++j){size_t regid;if(!expression(args[j],regid))return false;locals.emplace(fn->params[j],regid);}
        inline_slots=&locals;inline_scope=b->v->scope();
        for(size_t j=args.size();j<fn->params.size();++j){size_t regid;if(!fn->defaults[j]||!expression(fn->defaults[j],regid)){inline_slots=nullptr;inline_scope.reset();return false;}locals.emplace(fn->params[j],regid);}
        bool ok=true;
        for(const auto& [name,initializer]:fn->prefix){
            size_t value;
            if(!expression(initializer,value)||!locals.emplace(name,value).second){ok=false;break;}
        }
        if(!ok){inline_slots=nullptr;inline_scope.reset();return false;}
        if(fn->condition){
            vector<size_t> branches;size_t yes,no;
            ok=false_branches(fn->condition,branches)&&expression(fn->expression,yes);
            if(ok){
                id=reg();code.push_back({Op::Move,id,yes});
                size_t end=code.size();code.push_back({Op::Jump,0});
                for(auto j:branches)code[j].d=code.size();
                ok=expression(fn->alternate,no);
                if(ok){code.push_back({Op::Move,id,no});code[end].d=code.size();}
            }
        }else ok=expression(fn->expression,id);
        inline_slots=nullptr;inline_scope.reset();return ok;
    }
    bool resolve_collection(const string& name,size_t& id){
        if(slots.count(name)||string_slots.count(name))return false;
        auto found=collection_slots.find(name);if(found!=collection_slots.end()){id=found->second;return true;}
        auto b=lookup(name);if(!b)return false;auto v=b->v;
        // Aliases share the same collection object and native storage.
        for(size_t j=0;j<collections.size();++j)if(collections[j]==v){id=j;collection_slots.emplace(name,id);return true;}
        auto pl=clvs_hash_enabled()&&v->type_id==LVSId::List?clvs_native_list(v):nullptr;
        auto pt=clvs_hash_enabled()&&v->type_id==LVSId::Tuple?clvs_native_tuple(v):nullptr;
        auto ph=v->type_id==LVSId::Dict?clvs_packed_dict(v):v->type_id==LVSId::Set?clvs_packed_set(v):nullptr;
        // A specialization is valid only for integer sequences or string->integer dictionaries.
        // No arbitrary calls or collection rebinding can occur in the same typed plan.
        unsigned char kind=0;
        if((b->type=="lst"||b->type=="lst:int"||b->type=="lst:string"||b->type=="lst:str"||b->type=="lst:any"||b->type=="any")&&v->type_id==LVSId::List){
            auto typed=dynamic_cast<const LVSTypedList*>(v.get());if(typed){if(typed->element_type=="int")kind=1;else if(typed->element_type=="string"||typed->element_type=="str")kind=2;else if(typed->element_type!="any")return false;}
            if(pl){if(pl->native_values.size()||(typed&&typed->element_type=="int"))kind=1;}
            else for(const auto& item:v->a()){unsigned char t=item->is_integer()?1:item->type_id==LVSId::String?2:0;if(!t||(kind&&kind!=t))return false;kind=t;}
        }else if(v->type_id==LVSId::Tuple&&(b->type=="tuple"||b->type.compare(0,6,"tuple:")==0||b->type=="any")){
            if(pt)kind=1;else for(const auto& item:clvs_sequence(v)){unsigned char t=item->is_integer()?1:item->type_id==LVSId::String?2:0;if(!t||(kind&&kind!=t))return false;kind=t;}
        }else if(b->type=="dct"&&v->type_id==LVSId::Dict){
            if(!clvs_packed_dict(v))for(const auto& item:clvs_dict_entries(v))if(!item.second->is_integer())return false;
        }else if(v->type_id==LVSId::Set&&(b->type=="set"||b->type=="set:int"||b->type=="set:string"||b->type=="set:str"||b->type=="set:any"||b->type=="any")){
            auto typed=dynamic_cast<const LVSTypedSet*>(v.get());if(typed&&typed->element_type!="int"&&typed->element_type!="any"&&typed->element_type!="string"&&typed->element_type!="str")return false;
        }else return false;
        id=collections.size();collections.push_back(v);packed_tables.push_back(ph);packed_lists.push_back(pl);packed_tuples.push_back(pt);sequence_kinds.push_back(kind);collection_slots.emplace(name,id);return true;
    }
    bool resolve_pointer(const string& name,size_t& id){
        // Do not specialize captured inlined names or shadowed locals. Pointer
        // objects cannot be rebound/freed by a call within a typed plan.
        if(inline_slots||lexical_locals.count(name))return false;
        auto b=lookup(name);if(!b)return false;auto ptr=systcm_types::pointer(b->v);
        if(!ptr||ptr->type->floating)return false;
        for(size_t j=0;j<integer_pointers.size();++j)if(integer_pointers[j]==b->v){id=j;return true;}
        id=integer_pointers.size();integer_pointers.push_back(b->v);return true;
    }
    bool require_sequence_kind(size_t c,unsigned char kind){if(sequence_kinds[c]&&sequence_kinds[c]!=kind)return false;sequence_kinds[c]=kind;return true;}
#if defined(LUMINO_COMPACT_BUILD) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif
    static V box_int(const Reg& r){return r.wide()?integer(r.value()):integer_small(r.small.value);}
    static void unbox_int(Reg& r,const V& v){if(v->type_id==LVSId::SmallInt)r.set(v->small_value());else r.set(asint(v));}
    static size_t list_index(const Reg& index,size_t n){
        if(index.wide())throw Error("integer too large for index");
        auto j=index.small.value;
        if(j<0){if(n>static_cast<size_t>(INT64_MAX))throw Error("IndexError: index out of bounds");j+=static_cast<int64_t>(n);}
        if(j<0||static_cast<uint64_t>(j)>=n)throw Error("IndexError: index out of bounds");return static_cast<size_t>(j);
    }
#if defined(LUMINO_COMPACT_BUILD) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("Os")
#endif
    size_t freg(double v=0,Binding* b=nullptr){size_t id=floats.size();floats.push_back({v});float_bindings.push_back(b);float_dirty.push_back(0);return id;}
    size_t breg(bool v=false,Binding* b=nullptr){size_t id=bools.size();bools.push_back({v});bool_bindings.push_back(b);bool_dirty.push_back(0);return id;}
    static Binding* lookup_existing(const S& scope,const string& name){
        for(auto s=scope.get();s;s=s->parent_.get()){
            auto i=s->data.find(name);if(i!=s->data.end())return &i->second;
            if(s->resolver)return nullptr;
        }
        return nullptr;
    }
    Binding* lookup(const string& name){
        return lexical_locals.count(name)?nullptr:lookup_existing(context,name);
    }
    bool resolve_float(const string& name,size_t& id){
        if(slots.count(name))return false;
        auto it=float_slots.find(name);if(it!=float_slots.end()){id=it->second;return true;}
        auto b=lookup(name);if(!b||(b->type!="float"&&b->type!="any")||b->v->type_id!=LVSId::Float)return false;
        id=freg(b->v->d(),b);float_slots.emplace(name,id);return true;
    }
    bool resolve_bool(const string& name,size_t& id){
        if(slots.count(name))return false;
        auto it=bool_slots.find(name);if(it!=bool_slots.end()){id=it->second;return true;}
        auto b=lookup(name);if(!b||(b->type!="bool"&&b->type!="any")||b->v->type_id!=LVSId::Bool)return false;
        id=breg(b->v->b(),b);bool_slots.emplace(name,id);return true;
    }
    string expr_type(R n){
        if(!n)return "";
        auto k=n->k();
        if(k=="name"){if(inline_slots){size_t id;if(inline_slots->count(n->t)||resolve_capture(n->t,id))return "int";return "";}if(slots.count(n->t))return "int";if(string_slots.count(n->t))return "string";if(float_slots.count(n->t))return "float";if(bool_slots.count(n->t))return "bool";auto b=lookup(n->t);if(!b)return "";auto t=b->type;if(t=="any"&&b->v&&(b->v->is_integer()||b->v->type_id==LVSId::Float||b->v->type_id==LVSId::Bool||b->v->type_id==LVSId::String))return b->v->k();return t=="str"?"string":t;}
        if(k=="num")return n->t.find_first_of(".eE")==string::npos?"int":"float";
        if(k=="str"||k=="format")return "string";
        if(k=="literal")return n->t=="TRUE"||n->t=="FALSE"?"bool":"";
        if(k=="un")return n->t=="!"||n->t=="NOT"?"bool":expr_type(n->a()[0]);
        if(k=="bin"){
            auto t=n->t;if(t=="<"||t=="<="||t==">"||t==">="||t=="=="||t=="!="||t=="AND"||t=="OR"||t=="in"||t=="NOT in")return "bool";
            auto x=expr_type(n->a()[0]),y=expr_type(n->a()[1]);
            if(x=="string"&&y=="string"&&t=="+")return "string";
            if((x=="int"||x=="float")&&(y=="int"||y=="float"))return t=="/"||x=="float"||y=="float"?"float":"int";
        }
        if(k=="index"&&n->a().size()==2){if(n->a()[0]->k()=="name"){size_t c;if(resolve_collection(n->a()[0]->t,c)&&collections[c]->type_id!=LVSId::Set)return sequence_kinds[c]==2?"string":"int";if(resolve_pointer(n->a()[0]->t,c))return "int";}if(expr_type(n->a()[0])=="string")return "string";}
        if(k=="call"&&n->a().size()>=1){auto f=n->a()[0];if(resolve_math(n))return "float";if(f->k()=="attr"){if(f->t=="find"||f->t=="rfind"||f->t=="len")return "int";return "string";}}
        return "";
    }
    bool float_expression(R n,size_t& id){
        if(!n)return false;
        if(expr_type(n)=="int"){size_t x;if(!expression(n,x))return false;id=freg();code.push_back({Op::IntToFloat,id,x});return true;}
        if(n->k()=="call"){
            auto fn=resolve_math(n);if(!fn)return false;size_t x;if(!float_expression(n->a()[1],x))return false;
            id=freg();size_t k=math_functions.size();math_functions.push_back(fn);code.push_back({Op::MathUnary,id,x,0,k});return true;
        }
        if(n->k()=="name")return resolve_float(n->t,id);
        if(n->k()=="num"){try{id=freg(parse_float(n->t));return true;}catch(...){return false;}}
        if(n->k()=="un"&&n->a().size()==1&&(n->t=="+"||n->t=="-")){
            size_t x;if(!float_expression(n->a()[0],x))return false;if(n->t=="+"){id=x;return true;}
            id=freg();code.push_back({Op::FloatNeg,id,x});return true;
        }
        if(n->k()!="bin"||n->a().size()!=2)return false;
        Op op;if(n->t=="+")op=Op::FloatAdd;else if(n->t=="-")op=Op::FloatSub;else if(n->t=="*")op=Op::FloatMul;else if(n->t=="/")op=Op::FloatDiv;else return false;
        size_t x,y;
        if(op==Op::FloatDiv){
            bool xi=expr_type(n->a()[0])=="int",yi=expr_type(n->a()[1])=="int";
            if(xi||yi){
                if(!(xi?expression(n->a()[0],x):float_expression(n->a()[0],x))||
                   !(yi?expression(n->a()[1],y):float_expression(n->a()[1],y)))return false;
                id=freg();code.push_back({xi?(yi?Op::RatioII:Op::RatioIF):Op::RatioFI,id,x,y});return true;
            }
        }
        if(!float_expression(n->a()[0],x)||!float_expression(n->a()[1],y))return false;
        id=freg();code.push_back({op,id,x,y});return true;
    }
    bool bool_expression(R n,size_t& id){
        if(!n)return false;
        if(n->k()=="name")return resolve_bool(n->t,id);
        if(n->k()=="literal"&&(n->t=="TRUE"||n->t=="FALSE")){id=breg(n->t=="TRUE");return true;}
        if(n->k()=="un"&&(n->t=="!"||n->t=="NOT")&&n->a().size()==1){size_t x;if(!bool_expression(n->a()[0],x))return false;id=breg();code.push_back({Op::BoolNot,id,x});return true;}
        if(n->k()=="bin"&&(n->t=="AND"||n->t=="OR")){
            size_t x,y;if(!bool_expression(n->a()[0],x))return false;id=breg();code.push_back({Op::BoolMove,id,x});
            size_t j=code.size();code.push_back({n->t=="AND"?Op::BoolFalseJump:Op::BoolTrueJump,0,id});
            if(!bool_expression(n->a()[1],y))return false;code.push_back({Op::BoolMove,id,y});code[j].d=code.size();return true;
        }
        if(n->k()=="bin"&&has({"<","<=",">",">=","==","!="},n->t)){
            size_t branch;if(!condition(n,branch))return false;id=breg();auto yes=breg(true),no=breg(false);
            code.push_back({Op::BoolMove,id,yes});size_t j=code.size();code.push_back({Op::Jump,0});code[branch].d=code.size();
            code.push_back({Op::BoolMove,id,no});code[j].d=code.size();return true;
        }
        return false;
    }
    bool float_statement(R n,size_t dst){
        if(float_bindings[dst]&&float_bindings[dst]->constant)return false;
        if(float_bindings[dst]&&float_bindings[dst]->type=="any"&&n->t=="="&&expr_type(n->a()[1])!="float")return false;Op op;
        if(n->t=="=")op=Op::FloatMove;else if(n->t=="+=")op=Op::FloatAdd;else if(n->t=="-=")op=Op::FloatSub;else if(n->t=="*=")op=Op::FloatMul;else if(n->t=="/=")op=Op::FloatDiv;else return false;
        size_t src;
        if(op==Op::FloatDiv&&expr_type(n->a()[1])=="int"){
            if(!expression(n->a()[1],src))return false;code.push_back({Op::RatioFI,dst,dst,src});return true;
        }
        size_t first=code.size(),first_reg=floats.size();
        if(!float_expression(n->a()[1],src))return false;
        // Write the final arithmetic result directly to the destination.
        // Earlier operations still execute in their original order.
        if(op==Op::FloatMove&&src>=first_reg&&code.size()>first&&code.back().d==src&&!float_bindings[src]){
            auto& last=code.back();switch(last.op){
                case Op::FloatAdd:case Op::FloatSub:case Op::FloatMul:case Op::FloatDiv:
                case Op::FloatNeg:case Op::IntToFloat:case Op::MathUnary:
                case Op::RatioII:case Op::RatioIF:case Op::RatioFI:
                    last.d=static_cast<uint32_t>(dst);return true;
                default:break;
            }
        }
        code.push_back({op,dst,op==Op::FloatMove?src:dst,src});return true;
    }
    bool bool_statement(R n,size_t dst){
        if((bool_bindings[dst]&&bool_bindings[dst]->constant)||n->t!="=")return false;size_t src;if(!bool_expression(n->a()[1],src))return false;
        code.push_back({Op::BoolMove,dst,src});return true;
    }
    explicit Plan(S s,bool ready,InlineLookup inliner={}):context(std::move(s)),inline_lookup(std::move(inliner)),smanip_ready(ready){}
    size_t strreg(string value={},Binding* b=nullptr){
        size_t id=strings.size();strings.push_back({std::move(value)});string_bindings.push_back(b);string_dirty.push_back(0);string_indexes.emplace_back();return id;
    }
    bool resolve_string(const string& name,size_t& id){
        // A loop counter shadows any external binding of the same name.
        if(slots.count(name))return false;
        auto it=string_slots.find(name);if(it!=string_slots.end()){id=it->second;return true;}
        auto b=lookup(name);
        if(!b||(b->type!="string"&&b->type!="str"&&b->type!="any")||b->v->type_id!=LVSId::String)return false;
        id=strreg(b->v->sread(),b);string_slots.emplace(name,id);return true;
    }
    bool string_literal(R n,string& result){
        if(!n)return false;
        if(n->k()=="str"){result=n->t;return true;}
        if(n->k()!="format")return false;
        for(auto& child:n->a()){if(child->k()!="str")return false;result+=child->t;}
        return true;
    }
    bool string_expression(R n,size_t& id){
        if(!n)return false;
        if(n->k()=="name")return resolve_string(n->t,id);
        string literal;if(string_literal(n,literal)){id=strreg(std::move(literal));return true;}
        if(n->k()=="format"){
            // Build the real interpolated string in a reusable register. Each
            // supported expression is evaluated once, in source order. No
            // speculative execution or length-only shortcut.
            id=strreg();code.push_back({Op::StrClear,id});
            for(const auto& part:n->a()){
                const auto type=expr_type(part);size_t value;
                if(type=="int"){
                    if(!expression(part,value))return false;
                    code.push_back({Op::StrAppendInt,id,value});
                }else if(type=="float"){
                    if(!float_expression(part,value))return false;
                    code.push_back({Op::StrAppendFloat,id,value});
                }else if(type=="bool"){
                    if(!bool_expression(part,value))return false;
                    code.push_back({Op::StrAppendBool,id,value});
                }else if(type=="string"){
                    if(!string_expression(part,value))return false;
                    code.push_back({Op::StrConcat,id,id,value});
                }else return false; // arbitrary values retain generic formatting
            }
            return true;
        }
        if(n->k()=="index"&&n->a().size()==2){size_t c,key,src;
            if(n->a()[0]->k()=="name"&&resolve_collection(n->a()[0]->t,c)){
                auto type=collections[c]->type_id;if((type!=LVSId::List&&type!=LVSId::Tuple)||!require_sequence_kind(c,2)||!expression(n->a()[1],key))return false;
                id=strreg();code.push_back({Op::ListGetString,id,c,key});return true;
            }
            if(!string_expression(n->a()[0],src)||!expression(n->a()[1],key))return false;id=strreg();code.push_back({Op::StrGetChar,id,src,key});return true;
        }
        if(n->k()=="bin"&&n->t=="+"&&n->a().size()==2){
            size_t x,y;if(!string_expression(n->a()[0],x)||!string_expression(n->a()[1],y))return false;
            id=strreg();code.push_back({Op::StrConcat,id,x,y});return true;
        }
        if(n->k()!="call"||n->a().empty())return false;
        auto f=n->a()[0];if(f->k()!="attr"||f->a().size()!=1)return false;
        auto base=f->a()[0];bool explicit_module=base->k()=="attr"&&base->t=="smanip"&&base->a().size()==1;
        if(explicit_module){if(!smanip_ready)return false;base=base->a()[0];}
        // A literal codec selecting a string result can remain in typed registers.
        // Text encodings producing bytes and dynamic/unknown names use generic LumVM.
        if(explicit_module&&f->t=="encode"&&n->a().size()==2){
            string name;if(!string_literal(n->a()[1],name))return false;
            name=smanip_impl::encoding_name(name);Op op;
            if(name=="base64")op=Op::StrEncode64;
            else if(name=="base64url")op=Op::StrEncode64Url;
            else if(name=="hex"||name=="base16")op=Op::StrEncodeHex;
            else return false;
            size_t src;if(!string_expression(base,src))return false;
            id=strreg();code.push_back({op,id,src});return true;
        }
        if(f->t=="replace"&&n->a().size()==3){
            size_t src,pattern,replacement;
            if(!string_expression(base,src)||!string_expression(n->a()[1],pattern)||!string_expression(n->a()[2],replacement))return false;
            id=strreg();code.push_back({Op::StrReplace,id,src,pattern,replacement});return true;
        }
        if(n->a().size()!=1)return false;
        Op op;
        if(f->t=="trim"||f->t=="strip")op=Op::StrTrim;
        else if(f->t=="upper")op=Op::StrUpper;
        else if(f->t=="lower")op=Op::StrLower;
        else if(explicit_module&&f->t=="lstrip")op=Op::StrLTrim;
        else if(explicit_module&&f->t=="rstrip")op=Op::StrRTrim;
        else if(explicit_module&&f->t=="capitalize")op=Op::StrCapitalize;
        else if(explicit_module&&f->t=="swapcase")op=Op::StrSwapcase;
        else return false;
        size_t src;if(!string_expression(base,src))return false;
        id=strreg();code.push_back({op,id,src});return true;
    }
    bool string_statement(R n,size_t dst){
        if(string_bindings[dst]&&string_bindings[dst]->constant)return false;
        if(n->t!="="&&n->t!="+=")return false;
        const auto& rhs=n->a()[1];
        // x = x + suffix can use the same in-place append as x += suffix.
        // The entire suffix is evaluated into its register first. Do not
        // rewrite arbitrary destinations or expressions with side effects.
        if(n->t=="="&&rhs->k()=="bin"&&rhs->t=="+"&&rhs->a().size()==2&&
           rhs->a()[0]->k()=="name"&&rhs->a()[0]->t==n->a()[0]->t){
            size_t left,right;
            if(!resolve_string(rhs->a()[0]->t,left)||left!=dst||!string_expression(rhs->a()[1],right))return false;
            code.push_back({Op::StrConcat,dst,dst,right});return true;
        }
        size_t src;if(!string_expression(rhs,src))return false;
        code.push_back({n->t=="="?Op::StrMove:Op::StrConcat,dst,n->t=="="?src:dst,src});
        return true;
    }
    template<class Integer=int64_t>
    size_t reg(Integer value=0,Binding* b=nullptr){
        size_t id=regs.size();regs.emplace_back();regs.back().set(std::move(value));bindings.push_back(b);dirty.push_back(0);return id;
    }
    size_t binding_reg(Binding* b){
        for(size_t j=0;j<bindings.size();++j)if(bindings[j]==b)return j;
        return b->v->type_id==LVSId::SmallInt?reg(b->v->small_value(),b):reg(b->v->i(),b);
    }
    bool resolve_capture(const string& name,size_t& id){
        // Resolve in the definition's scope, not the caller's loop locals.
        auto b=lookup_existing(inline_scope,name);
        if(!b||b->type!="int"||!b->v->is_integer())return false;
        id=binding_reg(b);return true;
    }
    bool resolve(const string& name,size_t& id){
        auto it=slots.find(name);if(it!=slots.end()){id=it->second;return true;}
        auto b=lookup(name);
        if(!b||(b->type!="int"&&b->type!="any")||!b->v->is_integer())return false;
        id=binding_reg(b);slots.emplace(name,id);return true;
    }
    bool literal(R n,cpp_int& result){
        if(!n)return false;
        if(n->k()=="num"&&!n->t.empty()&&n->t.find_first_not_of("0123456789")==string::npos){result=parseint(n->t);return true;}
        if(n->k()=="un"&&(n->t=="-"||n->t=="+")&&n->a().size()==1&&literal(n->a()[0],result)){if(n->t=="-")result=-result;return true;}
        return false;
    }
    bool expression(R n,size_t& id){
        if(!n)return false;
        if(n->k()=="name"){
            if(inline_slots){auto i=inline_slots->find(n->t);if(i==inline_slots->end())return resolve_capture(n->t,id);id=i->second;return true;}
            return resolve(n->t,id);
        }
        cpp_int v;if(literal(n,v)){id=reg(std::move(v));return true;}
        if(n->k()=="call"&&!n->a().empty()&&n->a()[0]->k()=="name")return inline_call(n,id);
        if(n->k()=="index"&&n->a().size()==2&&n->a()[0]->k()=="name"){
            size_t c,key;if(!resolve_collection(n->a()[0]->t,c)){
                if(!resolve_pointer(n->a()[0]->t,c)||!expression(n->a()[1],key))return false;
                id=reg();code.push_back({Op::PointerGetInt,id,c,key});return true;
            }
            if(collections[c]->type_id==LVSId::List||collections[c]->type_id==LVSId::Tuple){if(!require_sequence_kind(c,1)||!expression(n->a()[1],key))return false;id=reg();code.push_back({Op::ListGetInt,id,c,key});}
            else if(collections[c]->type_id==LVSId::Dict){if(expr_type(n->a()[1])=="int"){if(!expression(n->a()[1],key))return false;id=reg();code.push_back({Op::DictGetNumeric,id,c,key});}else{if(!string_expression(n->a()[1],key))return false;id=reg();code.push_back({Op::DictGetInt,id,c,key});}}else return false;
            return true;
        }
        if(n->k()=="call"&&n->a().size()==1){
            auto f=n->a()[0];
            if(f->k()=="attr"&&f->a().size()==1&&(f->t=="len"||f->t=="pop")){
                size_t src;
                if(f->a()[0]->k()=="name"&&resolve_collection(f->a()[0]->t,src)){
                    auto kind=collections[src]->type_id;
                    if(f->t=="len"&&(kind==LVSId::List||kind==LVSId::Tuple)){
                        id=reg();code.push_back({Op::ListLen,id,src});return true;
                    }
                    if(f->t=="pop"&&kind==LVSId::List&&require_sequence_kind(src,1)){
                        id=reg();code.push_back({Op::ListPopInt,id,src,static_cast<size_t>(source_line)});return true;
                    }
                    return false;
                }
                if(f->t!="len"||!string_expression(f->a()[0],src))return false;
                id=reg();code.push_back({Op::StrLen,id,src});return true;
            }
        }
        if(n->k()=="call"&&n->a().size()==2){
            auto f=n->a()[0];if(f->k()!="attr"||f->a().size()!=1)return false;
            auto base=f->a()[0];bool explicit_module=base->k()=="attr"&&base->t=="smanip"&&base->a().size()==1;
            if(explicit_module){if(!smanip_ready)return false;base=base->a()[0];}
            if(f->t!="find"&&!(explicit_module&&f->t=="rfind"))return false;
            size_t src,pattern;if(!string_expression(base,src)||!string_expression(n->a()[1],pattern))return false;
            id=reg();code.push_back({f->t=="find"?Op::StrFind:Op::StrRFind,id,src,pattern});return true;
        }
        if(n->k()!="bin"||n->a().size()!=2)return false;
        Op op;if(n->t=="+")op=Op::Add;else if(n->t=="-")op=Op::Sub;else if(n->t=="*")op=Op::Mul;else if(n->t=="%")op=Op::Mod;else if(n->t=="/%")op=Op::FloorDiv;else if(n->t=="BAND")op=Op::BitAnd;else if(n->t=="BOR")op=Op::BitOr;else if(n->t=="XOR")op=Op::BitXor;else return false;
        size_t x,y;if(!expression(n->a()[0],x))return false;
        // For a positive power of two, floor remainder is the low-bit mask,
        // including negative integers and arbitrary-precision integers.
        cpp_int divisor;
        if(op==Op::Mod&&literal(n->a()[1],divisor)&&divisor>0&&divisor<=INT64_MAX&&(divisor&(divisor-1))==0){
            y=reg(cpp_int(divisor-1));op=Op::BitAnd;
        }else if(!expression(n->a()[1],y))return false;
        id=reg();code.push_back({op,id,x,y});return true;
    }
    bool condition(R n,size_t& branch){
        if(!n)return false;
        // The same lookup handles direct membership and a temporary dict.keys()
        // list, whose pure argument cannot mutate the dictionary.
        R target,key;bool positive=true,keys_only=false;
        if(n->k()=="bin"&&n->a().size()==2&&(n->t=="in"||n->t=="NOT in")){
            target=n->a()[1];key=n->a()[0];positive=n->t=="in";
        }else if(n->k()=="call"&&n->a().size()==2){
            auto member=n->a()[0];
            if(member->k()=="attr"&&member->t=="contains"&&member->a().size()==1){
                target=member->a()[0];key=n->a()[1];
                if(target->k()=="call"&&target->a().size()==1){
                    auto f=target->a()[0];
                    if(f->k()=="attr"&&f->t=="keys"&&f->a().size()==1){target=f->a()[0];keys_only=true;}
                }
            }
        }
        if(target&&target->k()=="name"){
            if(!keys_only&&expr_type(target)=="string"&&expr_type(key)=="string"){
                size_t hay,needle;if(!string_expression(target,hay)||!string_expression(key,needle))return false;
                branch=code.size();code.push_back({positive?Op::StrContains:Op::StrNotContains,0,hay,needle});return true;
            }
            size_t c,x;if(!resolve_collection(target->t,c))return false;
            auto kind=collections[c]->type_id;Op op;
            if(keys_only&&kind!=LVSId::Dict)return false;
            if(kind==LVSId::Set&&expr_type(key)=="string"){
                if(!string_expression(key,x))return false;op=positive?Op::SetContainsString:Op::SetNotContainsString;
            }else if(kind==LVSId::Dict&&expr_type(key)=="string"){
                if(!string_expression(key,x))return false;op=positive?Op::DictContainsString:Op::DictNotContainsString;
            }else{
                if(!expression(key,x))return false;
                if(kind==LVSId::Set)op=positive?Op::SetContainsInt:Op::SetNotContainsInt;
                else if(kind==LVSId::Dict)op=positive?Op::DictContainsInt:Op::DictNotContainsInt;
                else if((kind==LVSId::List||kind==LVSId::Tuple)&&require_sequence_kind(c,1))op=positive?Op::ListContainsInt:Op::ListNotContainsInt;
                else return false;
            }
            branch=code.size();code.push_back({op,0,c,x});return true;
        }
        if(n->k()=="bin"&&n->a().size()==2&&has({"<","<=",">",">=","==","!="},n->t)){
            auto l=expr_type(n->a()[0]),r=expr_type(n->a()[1]);bool fp=l=="float"||r=="float";
            if(l=="string"&&r=="string"&&(n->t=="=="||n->t=="!=")){size_t x,y;if(!string_expression(n->a()[0],x)||!string_expression(n->a()[1],y))return false;branch=code.size();code.push_back({n->t=="=="?Op::StrEq:Op::StrNe,0,x,y});return true;}
            if((l!="int"&&l!="float")||(r!="int"&&r!="float"))return false;
            if(l!=r){
                size_t x,y;bool reversed=l=="float";
                if(!expression(n->a()[reversed?1:0],x)||!float_expression(n->a()[reversed?0:1],y))return false;
                unsigned cmp=n->t=="<"?0:n->t=="<="?1:n->t==">"?2:n->t==">="?3:n->t=="=="?4:5;
                branch=code.size();code.push_back({Op::MixedCompare,0,x,y,cmp+(reversed?8:0)});return true;
            }
            Op op;if(n->t=="<")op=fp?Op::FloatLess:Op::Less;else if(n->t=="<=")op=fp?Op::FloatLessEq:Op::LessEq;else if(n->t==">")op=fp?Op::FloatGreater:Op::Greater;else if(n->t==">=")op=fp?Op::FloatGreaterEq:Op::GreaterEq;else if(n->t=="==")op=fp?Op::FloatEq:Op::Eq;else op=fp?Op::FloatNe:Op::Ne;
            size_t x,y;if(fp){if(!float_expression(n->a()[0],x)||!float_expression(n->a()[1],y))return false;}else if(!expression(n->a()[0],x)||!expression(n->a()[1],y))return false;
            branch=code.size();code.push_back({op,0,x,y});return true;
        }
        if(expr_type(n)!="bool")return false;size_t id;if(!bool_expression(n,id))return false;branch=code.size();code.push_back({Op::BoolFalseJump,0,id});return true;
    }
    bool false_branches(R n,vector<size_t>& branches){
        if(n&&n->k()=="bin"&&n->t=="AND"&&n->a().size()==2)
            return false_branches(n->a()[0],branches)&&false_branches(n->a()[1],branches);
        if(n&&n->k()=="bin"&&n->t=="OR"&&n->a().size()==2){
            vector<size_t> left_false;
            if(!false_branches(n->a()[0],left_false))return false;
            auto done=code.size();code.push_back({Op::Jump,0});
            for(auto j:left_false)code[j].d=code.size();
            if(!false_branches(n->a()[1],branches))return false;
            code[done].d=code.size();return true;
        }
        // A constant condition requires no per-iteration truth test.
        cpp_int number;
        if(literal(n,number)||(n&&n->k()=="literal"&&(n->t=="TRUE"||n->t=="FALSE"||n->t=="VOID"||n->t=="NULL"))){
            bool yes=n->k()=="literal"?n->t=="TRUE":number!=0;
            if(!yes){branches.push_back(code.size());code.push_back({Op::Jump,0});}
            return true;
        }
        size_t branch;if(!condition(n,branch))return false;branches.push_back(branch);return true;
    }
    bool inline_method(R e){
        if(!inline_lookup||!e||e->k()!="call"||e->a().size()!=1)return false;
        auto m=e->a()[0];if(m->k()!="attr"||m->a().size()!=1||m->a()[0]->k()!="name"||has({"del","cscan","cscann"},m->t))return false;
        auto name=m->a()[0]->t;if(slots.count(name)||string_slots.count(name))return false;
        auto b=lookup(name);if(!b||b->v->type_id!=LVSId::Instance)return false;
        auto obj=b->v;auto sc=obj->scope();if(!sc||sc->resolver)return false;
        auto method=sc->data.find(m->t);if(method==sc->data.end()||method->second.v->type_id!=LVSId::Function)return false;
        auto f=method->second.v;if(f->scope()!=sc)return false;
        auto self=sc->data.find("self");if(self==sc->data.end()||self->second.v!=obj)return false;
        auto fn=inline_lookup(f);if(!fn||fn->effect_field.empty())return false;
        auto field=sc->data.find(fn->effect_field);
        if(field==sc->data.end()||field->second.type!="int"||field->second.constant||!field->second.v->is_integer())return false;
        size_t dst=binding_reg(&field->second),src;
        // Only a literal RHS is accepted: no additional reads, calls or side effects.
        cpp_int value;if(!literal(fn->expression,value))return false;src=reg(std::move(value));
        Op op;if(fn->effect_operator=="+=")op=Op::Add;else if(fn->effect_operator=="-=")op=Op::Sub;else if(fn->effect_operator=="*=")op=Op::Mul;else if(fn->effect_operator=="=")op=Op::Move;else return false;
        code.push_back({op,dst,op==Op::Move?src:dst,src});return true;
    }
    bool statement(R n){
        if(!n)return false;LineScope location(source_line,n->line);if(n->k()=="pass")return true;
        if(n->k()=="for"||n->k()=="while")return compile_loop(n,false);
        if(n->k()=="each")return compile_each(n,false);
        if(n->k()=="jump"&&n->t=="return"){
            if(n->a().size()>1)return false;
            if(n->a().empty()||(n->a()[0]->k()=="literal"&&n->a()[0]->t=="VOID")){
                code.push_back({Op::ReturnValue,0,0});return true;
            }
            auto v=n->a()[0];auto t=expr_type(v);size_t id;
            if(t=="int"&&expression(v,id)){code.push_back({Op::ReturnValue,1,id});return true;}
            if(t=="bool"&&bool_expression(v,id)){code.push_back({Op::ReturnValue,2,id});return true;}
            if(t=="float"&&float_expression(v,id)){code.push_back({Op::ReturnValue,3,id});return true;}
            if(t=="string"&&string_expression(v,id)){code.push_back({Op::ReturnValue,4,id});return true;}
            return false;
        }
        if(n->k()=="jump"&&(n->t=="break"||n->t=="continue")){
            for(auto it=loop_controls.rbegin();it!=loop_controls.rend();++it){
                if(!n->u.empty()&&it->kind!=n->u)continue;
                auto& pending=n->t=="break"?it->breaks:it->continues;
                pending.push_back(code.size());code.push_back({Op::Jump,0});return true;
            }
            // A targeted exit can cross an unsupported enclosing loop; let
            // the generic engine propagate that signal instead of guessing.
            return false;
        }

        if(n->k()=="if"){
            vector<size_t> ends;
            for(size_t i=0;i<n->a().size();i+=2){
                vector<size_t> branches;bool test=bool(n->a()[i]);if(test&&!false_branches(n->a()[i],branches))return false;
                for(auto& st:n->a()[i+1]->a())if(!statement(st))return false;
                if(test){if(i+2<n->a().size()){ends.push_back(code.size());code.push_back({Op::Jump,0});}for(auto branch:branches)code[branch].d=code.size();}
            }
            for(size_t j:ends)code[j].d=code.size();return true;
        }
        if(n->k()=="expr"&&n->a().size()==1){
            auto e=n->a()[0];if(e->k()=="call"&&e->a().size()==1)return inline_method(e);if(e->k()!="call"||e->a().size()!=2)return false;
            auto fn=e->a()[0];if(fn->k()!="attr"||(fn->t!="append"&&fn->t!="add")||fn->a().size()!=1||fn->a()[0]->k()!="name")return false;
            size_t c,src;if(!resolve_collection(fn->a()[0]->t,c))return false;
            if(collections[c]->type_id==LVSId::List&&fn->t=="append"&&expr_type(e->a()[1])=="string"){
                if(!require_sequence_kind(c,2)||!string_expression(e->a()[1],src))return false;code.push_back({Op::ListAppendString,c,src});return true;
            }
            if(!expression(e->a()[1],src))return false;
            if(collections[c]->type_id==LVSId::List&&fn->t=="append"){if(!require_sequence_kind(c,1))return false;code.push_back({Op::ListAppendInt,c,src});}
            else if(collections[c]->type_id==LVSId::Set){
                auto typed=dynamic_cast<const LVSTypedSet*>(collections[c].get());
                if(typed&&typed->element_type!="int"&&typed->element_type!="any")return false;
                code.push_back({Op::SetAddInt,c,src});
            }else return false;return true;
        }
        if(n->k()=="assign"&&n->t=="="&&n->a().size()==2&&n->a()[0]->k()=="index"){
            auto lhs=n->a()[0];if(lhs->a().size()!=2||lhs->a()[0]->k()!="name")return false;
            size_t c,src,key;size_t first=code.size();if(!resolve_collection(lhs->a()[0]->t,c)){
                if(!resolve_pointer(lhs->a()[0]->t,c)||!expression(n->a()[1],src)||!expression(lhs->a()[1],key))return false;
                code.push_back({Op::PointerSetInt,c,key,src});return true;
            }
            if(collections[c]->type_id==LVSId::List&&expr_type(n->a()[1])=="string"){
                if(!require_sequence_kind(c,2)||!string_expression(n->a()[1],src)||!expression(lhs->a()[1],key))return false;code.push_back({Op::ListSetString,c,key,src});return true;
            }
            if(!expression(n->a()[1],src))return false;
            if(collections[c]->type_id==LVSId::List){if(!require_sequence_kind(c,1)||!expression(lhs->a()[1],key))return false;code.push_back({Op::ListSetInt,c,key,src});
                if(code.size()==first+3){auto& get=code[first];auto& add=code[first+1];
                    if(get.op==Op::ListGetInt&&get.a==c&&get.b==key&&add.op==Op::Add&&add.a==get.d&&add.d==src&&add.d!=key&&get.d!=key)get.op=Op::ListGetAddHint;
                }}
            else if(collections[c]->type_id==LVSId::Dict){if(expr_type(lhs->a()[1])=="int"){if(!expression(lhs->a()[1],key))return false;code.push_back({Op::DictSetNumeric,c,key,src});
                // Only mark a straight-line get/add/store sequence. The normal
                // instructions remain available for arbitrary precision fallback.
                if(code.size()==first+3){auto& get=code[first];auto& add=code[first+1];
                    if(get.op==Op::DictGetNumeric&&get.a==c&&get.b==key&&add.op==Op::Add&&add.a==get.d&&add.d==src&&add.d!=key&&get.d!=key)get.op=Op::DictGetAddHint;
                }}else{if(!string_expression(lhs->a()[1],key))return false;code.push_back({Op::DictSetInt,c,key,src});
                if(code.size()==first+3){auto& get=code[first];auto& add=code[first+1];
                    if(get.op==Op::DictGetInt&&get.a==c&&get.b==key&&add.op==Op::Add&&add.a==get.d&&add.d==src)get.op=Op::DictGetAddStringHint;
                }}}else return false;
            return true;
        }
        if(n->k()!="assign"||n->a().size()!=2||n->a()[0]->k()!="name")return false;
        size_t dst,src;if(!resolve(n->a()[0]->t,dst)){if(resolve_string(n->a()[0]->t,dst))return string_statement(n,dst);if(resolve_float(n->a()[0]->t,dst))return float_statement(n,dst);if(resolve_bool(n->a()[0]->t,dst))return bool_statement(n,dst);return false;}
        size_t first=code.size(),first_reg=regs.size();if(!expression(n->a()[1],src))return false;
        if(bindings[dst]&&bindings[dst]->constant)return false;
        Op op;if(n->t=="=")op=Op::Move;else if(n->t=="+=")op=Op::Add;else if(n->t=="-=")op=Op::Sub;else if(n->t=="*=")op=Op::Mul;else if(n->t=="%=")op=Op::Mod;else return false;
        // The last result of a pure integer expression can be written straight
        // to its destination. No public binding is changed before RHS evaluation.
        if(op==Op::Move&&src>=first_reg&&code.size()>first&&code.back().d==src&&!bindings[src]){
            auto& last=code.back();switch(last.op){
            case Op::Add:case Op::Sub:case Op::Mul:case Op::Mod:case Op::FloorDiv:
            case Op::BitAnd:case Op::BitOr:case Op::BitXor:case Op::ListGetInt:
            case Op::PointerGetInt:case Op::ListLen:case Op::ListPopInt:case Op::DictGetNumeric:case Op::DictGetInt:case Op::StrLen:case Op::StrFind:case Op::StrRFind:
                last.d=static_cast<uint32_t>(dst);return true;
            default:break;}
        }
        code.push_back({op,dst,op==Op::Move?src:dst,src});return true;
    }
    bool compile_loop(R n,bool outer){
        LineScope location(source_line,n->line);
        bool isfor=n->k()=="for";
        if(!isfor&&n->k()!="while")return false;
        vector<LocalSlot> counter_scope;
        if(isfor){
            auto d=n->a()[0];cpp_int start;
            if(d->names!=vector<string>{"int"}||d->a().size()!=1)return false;
            if(literal(d->a()[0],start)){
                hide_local(d->t,counter_scope);
                if(outer)slots.emplace(d->t,reg(std::move(start)));
                else {auto src=reg(std::move(start)),dst=reg();slots.emplace(d->t,dst);code.push_back({Op::Move,dst,src});}
            }else{
                size_t src;if(!expression(d->a()[0],src))return false;
                hide_local(d->t,counter_scope);auto dst=reg();slots.emplace(d->t,dst);
                code.push_back({Op::Move,dst,src});
            }
        }
        size_t top=code.size();vector<size_t> branches;
        if(!false_branches(n->a()[isfor?1:0],branches))return false;
        loop_controls.push_back({isfor?"for":"while",{},{}});
        set<string> declared;
        vector<LocalSlot> locals;
        for(auto& st:n->a()[isfor?3:1]->a()){
            LineScope location(source_line,st->line);
            if(st->k()=="decl"){
                if(st->a().size()!=1||!declared.insert(st->t).second)return false;
                size_t src;
                if(st->names==vector<string>{"int"}){
                    size_t first_reg=regs.size(),first=code.size();
                    if(!expression(st->a()[0],src))return false;
                    hide_local(st->t,locals);
                    if(src>=first_reg&&code.size()>first&&code.back().d==src&&!bindings[src])slots.emplace(st->t,src);
                    else {auto dst=reg();slots.emplace(st->t,dst);code.push_back({Op::Move,dst,src});}
                }
                else if(st->names==vector<string>{"string"}||st->names==vector<string>{"str"}){
                    const auto first_reg=strings.size(),first=code.size();
                    if(!string_expression(st->a()[0],src))return false;
                    hide_local(st->t,locals);
                    // A fresh string computation already has a private slot.
                    // A literal or existing binding must still be copied.
                    if(src>=first_reg&&code.size()>first&&code.back().d==src&&!string_bindings[src]){
                        const auto op=code.back().op;
                        if(op==Op::StrConcat||op==Op::StrClear||op==Op::StrAppendInt||op==Op::StrAppendFloat||op==Op::StrAppendBool){
                            string_slots.emplace(st->t,src);continue;
                        }
                    }
                    auto dst=strreg();string_slots.emplace(st->t,dst);code.push_back({Op::StrMove,dst,src});
                }else if(st->names==vector<string>{"float"}){
                    if(!float_expression(st->a()[0],src))return false;
                    hide_local(st->t,locals);auto dst=freg();float_slots.emplace(st->t,dst);code.push_back({Op::FloatMove,dst,src,src});
                }else if(st->names==vector<string>{"bool"}){
                    if(!bool_expression(st->a()[0],src))return false;
                    hide_local(st->t,locals);auto dst=breg();bool_slots.emplace(st->t,dst);code.push_back({Op::BoolMove,dst,src});
                }else return false;
            }else if(!statement(st))return false;
        }
        // Body declarations are not in scope in the for update expression.
        restore_locals(locals);
        // A for-continue must execute the update, unlike a while-continue.
        size_t update=code.size();
        if(isfor&&!statement(n->a()[2]))return false;
        // Retain original instruction positions for all patched jump targets.
        // Only fuse an actual body/update add, never a condition instruction.
        if(code.size()>top&&code.back().op==Op::Add&&(!isfor||code.size()>update)){
            auto& last=code.back();
            last.op=code[top].op==Op::Less?Op::AddLoopLess:Op::AddJump;
            last.c=static_cast<uint32_t>(top);
        }
        code.push_back({Op::Jump,top});
        for(auto branch:branches)code[branch].d=static_cast<uint32_t>(code.size());
        for(auto jump:loop_controls.back().breaks)code[jump].d=static_cast<uint32_t>(code.size());
        for(auto jump:loop_controls.back().continues)code[jump].d=static_cast<uint32_t>(isfor?update:top);
        loop_controls.pop_back();
        restore_locals(counter_scope);
        return true;
    }
    static bool writes_name(const R& n,const string& name){
        if(!n)return false;
        if(n->k()=="assign"&&!n->a().empty()&&n->a()[0]->k()=="name"&&n->a()[0]->t==name)return true;
        for(const auto& child:n->a())if(writes_name(child,name))return true;
        return false;
    }
    bool compile_each(R n,bool outer=true){
        if(n->a().size()!=3||n->a()[1]->k()!="name")return false;
        auto d=n->a()[0];auto name=n->a()[1]->t;
        if(lexical_locals.count(name)||slots.count(name)||string_slots.count(name))return false;
        auto serial=to_string(snapshot_serial++);const string snapshot="\001snapshot"+serial,counter="\001counter"+serial;
        auto b=lookup(name);if(!b)return false;
        size_t length=0;auto entry_type=d->names;
        if(outer&&b->v->type_id==LVSId::String&&(entry_type==vector<string>{"string"}||entry_type==vector<string>{"str"}||entry_type==vector<string>{"char"}||entry_type==vector<string>{"any"})){
            if(entry_type==vector<string>{"char"}&&writes_name(n->a()[2],d->t))return false;
            entry_type={"string"};
            length=string_group_count(b->v->sread());string_slots.emplace(snapshot,strreg(b->v->sread()));
        }else{
            size_t c;if(!resolve_collection(name,c))return false;
            if(!outer)nested_snapshot_sources.push_back(c);
            auto v=collections[c];if(v->type_id!=LVSId::List&&v->type_id!=LVSId::Tuple&&v->type_id!=LVSId::Set)return false;
            unsigned char kind=entry_type==vector<string>{"int"}?1:(entry_type==vector<string>{"string"}||entry_type==vector<string>{"str"})?2:0;
            if(v->type_id==LVSId::Set){
                if(!outer)return false;
                for(const auto& item:clvs_sequence(v)){
                    unsigned char t=item->is_integer()?1:item->type_id==LVSId::String?2:0;
                    if(!t||(kind&&kind!=t))return false;kind=t;
                }
            }else if(entry_type==vector<string>{"any"})kind=sequence_kinds[c];
            if(entry_type==vector<string>{"any"}&&kind)entry_type={kind==1?"int":"string"};
            if(!kind||entry_type==vector<string>{"char"}||!require_sequence_kind(c,kind))return false;
            // Snapshot even if the body mutates the source.
            auto copy=v->type_id==LVSId::Set?clvs_runtime_sequence(clvs_sequence(v).copy(),"lst"):v->clone();
            length=clvs_collection_size(copy);auto id=collections.size();
            collections.push_back(copy);packed_tables.push_back(nullptr);
            packed_lists.push_back(clvs_native_list(copy));packed_tuples.push_back(clvs_native_tuple(copy));
            sequence_kinds.push_back(kind);collection_slots.emplace(snapshot,id);
        }
        if(length>static_cast<size_t>(INT64_MAX))return false;
        auto make=[](string kind,string t,vector<R> children={},vector<string> names={}){
            auto r=make_shared<Recipe>();r->kind=std::move(kind);r->t=std::move(t);r->children=std::move(children);r->names=std::move(names);return r;};
        auto index=make("name",counter);
        auto init=make("decl",counter,{make("num","0")},{"int"});
        auto cond=make("bin","<",{index,make("num",to_string(length))});
        auto update=make("assign","+=",{index,make("num","1")});
        auto entry=make("decl",d->t,{make("index","",{make("name",snapshot),index})},entry_type);
        auto body=make("block","",n->a()[2]->a());body->children.insert(body->children.begin(),entry);
        bool ok=compile_loop(make("for","",{init,cond,update,body}),outer);
        collection_slots.erase(snapshot);string_slots.erase(snapshot);return ok;
    }
    bool compile(R n){if(!(n->k()=="each"?compile_each(n):compile_loop(n,true)))return false;code.push_back({Op::Halt});
        for(auto c:nested_snapshot_sources)for(const auto& i:code){
            if((i.op==Op::ListSetInt||i.op==Op::ListSetString||i.op==Op::ListAppendInt||i.op==Op::ListAppendString)&&i.d==c)return false;
            if(i.op==Op::ListPopInt&&i.a==c)return false;
            if(i.op==Op::ListGetAddHint&&i.a==c)return false;
        }
        for(size_t j=0;j+1<code.size();++j){
            auto& head=code[j];auto& next=code[j+1];
            if(head.op==Op::Mul&&next.op==Op::Add&&(next.a==head.d||next.b==head.d)){
                if(j+2<code.size()&&code[j+2].op==Op::Mod&&code[j+2].a==next.d){head.op=Op::MulAddModHint;j+=2;}
                else{head.op=Op::MulAddHint;++j;}
            }else if(head.op==Op::Add&&next.op==Op::Mod&&next.a==head.d){head.op=Op::AddModHint;++j;}
        }
        if(!strings.empty()){
            vector<unsigned char> written(strings.size(),0);
            for(const auto& i:code)switch(i.op){
                case Op::StrMove:case Op::StrConcat:case Op::StrTrim:case Op::StrLTrim:case Op::StrRTrim:
                case Op::StrUpper:case Op::StrLower:case Op::StrCapitalize:case Op::StrSwapcase:case Op::StrReplace:
                case Op::StrEncode64:case Op::StrEncode64Url:case Op::StrEncodeHex:case Op::ListGetString:case Op::StrGetChar:case Op::StrClear:case Op::StrAppendInt:case Op::StrAppendFloat:case Op::StrAppendBool:written[i.d]=1;break;
                default:break;
            }
            for(auto& i:code)if((i.op==Op::StrEq||i.op==Op::StrNe)&&!written[i.a]&&!written[i.b]){
                bool eq=strings[i.a].value==strings[i.b].value;
                i.op=eq==(i.op==Op::StrEq)?Op::Nop:Op::Jump;
            }
        }
        return true;
    }
#if defined(LUMINO_COMPACT_BUILD) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif
    static int compare(const Reg& a,const Reg& b){
        if(!a.wide()&&!b.wide())return a.small.value<b.small.value?-1:a.small.value>b.small.value?1:0;
        auto x=a.value(),y=b.value();return x<y?-1:x>y?1:0;
    }
    template<Op O> static inline void basic_arithmetic(Reg& dest,const Reg& a,const Reg& b){
#if defined(__GNUC__) || defined(__clang__)
        if(!a.wide()&&!b.wide()){
            int64_t r=0;bool overflow;
            if constexpr(O==Op::Add)overflow=__builtin_add_overflow(a.small.value,b.small.value,&r);
            else if constexpr(O==Op::Sub)overflow=__builtin_sub_overflow(a.small.value,b.small.value,&r);
            else overflow=__builtin_mul_overflow(a.small.value,b.small.value,&r);
            if(!overflow){dest.small.value=r;if(dest.wide())dest.large.reset();return;}
        }
#endif
        auto x=a.value(),y=b.value();
        if constexpr(O==Op::Add)dest.set(cpp_int(x+y));else if constexpr(O==Op::Sub)dest.set(cpp_int(x-y));else dest.set(cpp_int(x*y));
    }
    static void arithmetic(Op op,Reg& dest,const Reg& a,const Reg& b){
#if defined(__GNUC__) || defined(__clang__)
        if(!a.wide()&&!b.wide()){
            int64_t x=a.small.value,y=b.small.value;
            if(op==Op::Mod||op==Op::FloorDiv){
                if(y==0)throw Error("ZeroDivisionError: division by zero");
                if(x!=INT64_MIN||y!=-1){auto q=x/y,r=x%y;if(r!=0&&((r<0)!=(y<0))){--q;r+=y;}dest.set(op==Op::Mod?r:q);return;}
            }else if(op==Op::BitAnd||op==Op::BitOr||op==Op::BitXor){dest.set(op==Op::BitAnd?x&y:op==Op::BitOr?x|y:x^y);return;}
        }
        if(!a.wide()&&!b.wide()&&(op==Op::Add||op==Op::Sub||op==Op::Mul)){
            int64_t r=0;
            bool overflow=op==Op::Add?__builtin_add_overflow(a.small.value,b.small.value,&r):op==Op::Sub?__builtin_sub_overflow(a.small.value,b.small.value,&r):__builtin_mul_overflow(a.small.value,b.small.value,&r);
            if(!overflow){dest.set(r);return;}
        }
#endif
        auto x=a.value(),y=b.value();
        if(op==Op::Add)dest.set(cpp_int(x+y));else if(op==Op::Sub)dest.set(cpp_int(x-y));else if(op==Op::Mul)dest.set(cpp_int(x*y));
        else if(op==Op::BitAnd)dest.set(cpp_int(x&y));else if(op==Op::BitOr)dest.set(cpp_int(x|y));else if(op==Op::BitXor)dest.set(cpp_int(x^y));
        else {if(y==0)throw Error("ZeroDivisionError: division by zero");cpp_int q=x/y,r=x%y;if(r!=0&&((r<0)!=(y<0))){--q;r+=y;}dest.set(op==Op::Mod?r:q);}
    }
    LUMINO_HOT void execute_string(const Instruction& ins){
        auto& dst=strings[ins.d].value;
        const auto& src=strings[ins.a].value;
        switch(ins.op){
        case Op::StrMove:
            if(ins.d==ins.a||dst==src)return;
            dst=src;string_written(ins.d,string_indexes[ins.a].length);return;
        case Op::StrEncode64:case Op::StrEncode64Url:
            smanip_impl::encode_base64_text(src,dst,ins.op==Op::StrEncode64Url);break;
        case Op::StrEncodeHex:smanip_impl::encode_hex_text(src,dst);break;
        case Op::StrConcat:{
            const auto& rhs=strings[ins.b].value;
            // Cache the count before changing the strings: dst may alias
            // either input (including self-concatenation).
            const auto length=string_indexes[ins.a].concat_length(src,rhs,string_indexes[ins.b]);
            if(ins.d==ins.a)dst.append(rhs);
            else if(ins.d==ins.b){auto temp=src+rhs;dst=std::move(temp);}
            else {dst.assign(src);dst.append(rhs);}
            string_written(ins.d,length);return;
        }
        case Op::StrTrim:case Op::StrLTrim:case Op::StrRTrim:{
            size_t p=ins.op==Op::StrRTrim?0:src.find_first_not_of(" \t\r\n");
            size_t q=ins.op==Op::StrLTrim?src.size():src.find_last_not_of(" \t\r\n");
            if(p==string::npos||q==string::npos)dst.clear();
            else dst.assign(src,p,ins.op==Op::StrLTrim?src.size()-p:q-p+1);
            break;
        }
        case Op::StrReplace:{
            const auto& pattern=strings[ins.b].value;const auto& replacement=strings[ins.c].value;
            if(pattern.empty())throw Error("empty replacement pattern unsupported");
            dst=src;size_t p=0;while((p=dst.find(pattern,p))!=string::npos){dst.replace(p,pattern.size(),replacement);p+=replacement.size();}
            break;
        }
        case Op::StrUpper:
            dst=src;for(char& c:dst)c=smanip_impl::upper(static_cast<unsigned char>(c));break;
        case Op::StrLower:
            dst=src;for(char& c:dst)c=smanip_impl::lower(static_cast<unsigned char>(c));break;
        case Op::StrCapitalize:
            dst=src;for(size_t i=0;i<dst.size();++i)dst[i]=i?smanip_impl::lower(static_cast<unsigned char>(dst[i])):smanip_impl::upper(static_cast<unsigned char>(dst[i]));break;
        case Op::StrSwapcase:
            dst=src;for(char& c:dst){unsigned char v=static_cast<unsigned char>(c);c=smanip_impl::up(v)?smanip_impl::lower(v):smanip_impl::upper(v);}break;
        default:throw Error("invalid string VM opcode");
        }
        string_written(ins.d);
    }
    void flush(){
        for(size_t i=0;i<regs.size();++i)if(bindings[i]&&dirty[i])bindings[i]->v=box_int(regs[i]);
        for(size_t i=0;i<strings.size();++i)if(string_bindings[i]&&string_dirty[i])string_bindings[i]->v=text(strings[i].value);
        for(size_t i=0;i<floats.size();++i)if(float_bindings[i]&&float_dirty[i])float_bindings[i]->v=num(floats[i].value);
        for(size_t i=0;i<bools.size();++i)if(bool_bindings[i]&&bool_dirty[i])bool_bindings[i]->v=make_lumino_bool(bools[i].value);
    }
    void capture_return(const Instruction& ins){
        switch(ins.d){
            case 0:returned=val();break;
            case 1:returned=box_int(regs[ins.a]);break;
            case 2:returned=make_lumino_bool(bools[ins.a].value);break;
            case 3:returned=num(floats[ins.a].value);break;
            case 4:returned=text(strings[ins.a].value);break;
            default:throw Error("invalid typed LumVM return");
        }
    }
    bool tight_executed=false;
    bool typed_cache_allowed=false;
    // A checked native kernel for the common four-operation counted-loop shape.
    // The accumulator and counter stay in machine registers. If arithmetic
    // overflows, commit only completed iterations and resume at the exact
    // arithmetic instruction using the normal arbitrary-precision LumVM.
    template<Op O,int SourceMode,bool Controlled>
    bool tight_integer(const Instruction& body,const Instruction& inc,int64_t bound,size_t& pc){
#if defined(__GNUC__) || defined(__clang__)
        auto counter=regs[inc.d].small.value,acc=regs[body.d].small.value;
        const int64_t initial=counter,source=regs[body.b].small.value;
        // Monotone additive loops: the final accumulator is an extremum.
        // If it does not fit int64, keep the original checked loop and resume
        // at the exact overflowing instruction with arbitrary precision.
#if defined(__SIZEOF_INT128__)
        if constexpr((O==Op::Add||O==Op::Sub)&&SourceMode!=2){
            if(counter>=0&&counter<bound){
                using Wide=__int128_t;
                const Wide n=Wide(bound)-counter;
                const Wide delta=SourceMode==1?n*(Wide(counter)+bound-1)/2:n*source;
                const Wide result=Wide(acc)+(O==Op::Add?delta:-delta);
                if(result>=INT64_MIN&&result<=INT64_MAX){
                    regs[body.d].small.value=static_cast<int64_t>(result);
                    regs[inc.d].small.value=bound;
                    dirty[body.d]=dirty[inc.d]=1;tight_executed=true;return true;
                }
            }
        }
#endif
        bool overflow=false;
        while(counter<bound){
            if constexpr(Controlled){if((counter&255)==0)task_control::poll();}
            int64_t operand=SourceMode==1?counter:SourceMode==2?acc:source,result;
            if constexpr(O==Op::Add)overflow=__builtin_add_overflow(acc,operand,&result);
            else if constexpr(O==Op::Sub)overflow=__builtin_sub_overflow(acc,operand,&result);
            else overflow=__builtin_mul_overflow(acc,operand,&result);
            if(overflow)break;
            acc=result;++counter; // counter<bound<=INT64_MAX
        }
        if(counter!=initial){regs[body.d].small.value=acc;regs[inc.d].small.value=counter;dirty[body.d]=dirty[inc.d]=1;}
        tight_executed=true;
        if(overflow){pc=1;return false;}
        return true;
#else
        return false;
#endif
    }
    template<Op O,bool Controlled>
    bool tight_integer_dispatch(const Instruction& body,const Instruction& inc,int64_t bound,size_t& pc){
        if(body.b==inc.d)return tight_integer<O,1,Controlled>(body,inc,bound,pc);
        if(body.b==body.d)return tight_integer<O,2,Controlled>(body,inc,bound,pc);
        return tight_integer<O,0,Controlled>(body,inc,bound,pc);
    }
    template<Op O,bool Controlled>
    bool tight_float(const Instruction& body,const Instruction& inc,int64_t bound){
        auto counter=regs[inc.d].small.value;const auto initial=counter;
        double acc=floats[body.d].value,source=floats[body.b].value;
        while(counter<bound){
            if constexpr(Controlled){if((counter&255)==0)task_control::poll();}
            double v=body.b==body.d?acc:source;
            if constexpr(O==Op::FloatAdd)acc+=v;
            else if constexpr(O==Op::FloatSub)acc-=v;
            else acc*=v;
            ++counter;
        }
        if(counter!=initial){floats[body.d].value=acc;regs[inc.d].small.value=counter;float_dirty[body.d]=dirty[inc.d]=1;}
        tight_executed=true;return true;
    }
    template<bool Controlled>
    bool try_tight_loop(size_t& pc){
        if(code.size()!=5)return false;
        const auto& cond=code[0];const auto& body=code[1];const auto& inc=code[2];
        if(cond.op!=Op::Less||cond.d!=4||(inc.op!=Op::AddJump&&inc.op!=Op::AddLoopLess)||inc.c!=0||inc.d!=inc.a||inc.d!=cond.a||cond.b==inc.d||inc.b==inc.d||code[3].op!=Op::Jump||code[3].d!=0||code[4].op!=Op::Halt)return false;
        if(regs[inc.d].wide()||regs[cond.b].wide()||regs[inc.b].wide()||regs[inc.b].small.value!=1)return false;
        if(body.d!=body.a)return false;
        auto bound=regs[cond.b].small.value;
        if(body.op==Op::FloatAdd)return tight_float<Op::FloatAdd,Controlled>(body,inc,bound);
        if(body.op==Op::FloatSub)return tight_float<Op::FloatSub,Controlled>(body,inc,bound);
        if(body.op==Op::FloatMul)return tight_float<Op::FloatMul,Controlled>(body,inc,bound);
        if(body.op!=Op::Add&&body.op!=Op::Sub&&body.op!=Op::Mul)return false;
        if(body.d==inc.d||body.d==cond.b||body.d==inc.b||regs[body.d].wide()||regs[body.b].wide())return false;
        if(body.op==Op::Add)return tight_integer_dispatch<Op::Add,Controlled>(body,inc,bound,pc);
        if(body.op==Op::Sub)return tight_integer_dispatch<Op::Sub,Controlled>(body,inc,bound,pc);
        return tight_integer_dispatch<Op::Mul,Controlled>(body,inc,bound,pc);
    }
    // General checked strided accumulation kernel. It accepts both signed
    // directions and inclusive/exclusive bounds, including an initializer
    // evaluated into a register before the loop. Never skips iterations;
    // overflow resumes at the exact arithmetic/update opcode.
    template<bool Controlled>
    bool try_strided_loop(size_t& pc){
#if defined(__GNUC__) || defined(__clang__)
        if(code.size()!=5&&code.size()!=6)return false;
        size_t top=code.size()-5;
        const auto& test=code[top];const auto& body=code[top+1];const auto& inc=code[top+2];
        if(test.op!=Op::Less&&test.op!=Op::LessEq&&test.op!=Op::Greater&&test.op!=Op::GreaterEq)return false;
        if(test.d!=top+4||code[top+3].op!=Op::Jump||code[top+3].d!=top||code[top+4].op!=Op::Halt)return false;
        if(inc.op!=Op::Add&&inc.op!=Op::Sub&&inc.op!=Op::AddJump&&inc.op!=Op::AddLoopLess)return false;
        if((inc.op==Op::AddJump||inc.op==Op::AddLoopLess)&&inc.c!=top)return false;
        if(inc.d!=inc.a||inc.d!=test.a||inc.b==inc.d||test.b==inc.d||body.d!=body.a||
            body.d==inc.d||body.d==test.b||body.d==inc.b)return false;
        if(body.op!=Op::Add&&body.op!=Op::Sub&&body.op!=Op::Mul)return false;
        if(top&&(code[0].op!=Op::Move||code[0].d!=inc.d))return false;
        if(regs[inc.d].wide()||regs[inc.b].wide()||regs[test.b].wide()||regs[body.d].wide()||regs[body.b].wide()||
            (top&&regs[code[0].a].wide()))return false;
        int64_t step=regs[inc.b].small.value;
        if(inc.op==Op::Sub){if(step==INT64_MIN)return false;step=-step;}
        bool up=test.op==Op::Less||test.op==Op::LessEq;
        if((up&&step<=0)||(!up&&step>=0))return false;
        int64_t counter=top?regs[code[0].a].small.value:regs[inc.d].small.value;
        int64_t bound=regs[test.b].small.value,acc=regs[body.d].small.value,source=regs[body.b].small.value;
        bool inclusive=test.op==Op::LessEq||test.op==Op::GreaterEq;
        auto sync=[&]{regs[inc.d].set(counter);regs[body.d].set(acc);dirty[inc.d]=dirty[body.d]=1;};
        auto pending=[&]{return up?(inclusive?counter<=bound:counter<bound):(inclusive?counter>=bound:counter>bound);};
        uint64_t ticks=0;
        try{
            while(pending()){
                if constexpr(Controlled){if((ticks++&255)==0)task_control::poll();}
                int64_t rhs=body.b==inc.d?counter:body.b==body.d?acc:source,result;
                bool overflow=body.op==Op::Add?__builtin_add_overflow(acc,rhs,&result):
                    body.op==Op::Sub?__builtin_sub_overflow(acc,rhs,&result):__builtin_mul_overflow(acc,rhs,&result);
                if(overflow){sync();pc=top+1;tight_executed=true;return false;}
                acc=result;
                if(__builtin_add_overflow(counter,step,&result)){sync();pc=top+2;tight_executed=true;return false;}
                counter=result;
            }
        }catch(...){sync();throw;}
        sync();tight_executed=true;return true;
#else
        return false;
#endif
    }
    // Lower an exact typed modulus/branch/return loop to a native scalar
    // kernel. It evaluates the actual counter sequence; return value and
    // divisor are register-guarded, never inferred from a function name.
    bool try_modulo_return(){
#if defined(__GNUC__) || defined(__clang__)
        if(task_control::current||code.size()!=7)return false;
        const auto& test=code[0]; const auto& mod=code[1]; const auto& pred=code[2];
        const auto& ret=code[3]; const auto& inc=code[4];
        if((test.op!=Op::Less&&test.op!=Op::LessEq)||test.d!=6||
           mod.op!=Op::Mod||mod.b!=test.a||mod.a==mod.b||
           (pred.op!=Op::Eq&&pred.op!=Op::Ne)||pred.a!=mod.d||pred.d!=4||
           ret.op!=Op::ReturnValue||ret.d!=2||bool_bindings[ret.a]||
           (inc.op!=Op::AddLoopLess&&inc.op!=Op::AddJump)||inc.c!=0||
           inc.d!=inc.a||inc.d!=test.a||code[5].op!=Op::Jump||code[5].d!=0||code[6].op!=Op::Halt)return false;
        if(bindings[test.a]||bindings[mod.d]||mod.d==test.a||mod.d==mod.a||
           mod.d==test.b||mod.d==inc.b||mod.d==pred.b||pred.b==test.a||
           test.a==test.b||test.a==inc.b||regs[pred.b].wide()||regs[test.a].wide()||
           regs[test.b].wide()||regs[mod.a].wide()||regs[inc.b].wide())return false;
        int64_t counter=regs[test.a].small.value,bound=regs[test.b].small.value;
        const int64_t left=regs[mod.a].small.value, step=regs[inc.b].small.value, compare=regs[pred.b].small.value;
        if(counter<=0||step<=0||bound>INT64_MAX-step)return false;
        while(test.op==Op::Less?counter<bound:counter<=bound){
            auto remainder=left%counter;if(remainder<0)remainder+=counter;
            if((remainder==compare)==(pred.op==Op::Eq)){capture_return(ret);tight_executed=true;return true;}
            counter+=step;
        }
        tight_executed=true;return true;
#else
        return false;
#endif
    }
    // A native scan for the typed character/membership/update instruction
    // sequence. All values are the actual typed registers and collection
    // objects of this invocation; no function names or constant inputs assumed.
    bool try_group_count(){
#if defined(__GNUC__) || defined(__clang__)
        if(task_control::current||code.size()!=8)return false;
        const auto& test=code[0]; const auto& get=code[1]; const auto& move=code[2];
        const auto& pred=code[3]; const auto& action=code[4]; const auto& inc=code[5];
        if(test.op!=Op::Less||test.d!=7||get.op!=Op::StrGetChar||
           move.op!=Op::StrMove||move.a!=get.d||pred.b!=move.d||pred.d!=5||
           (pred.op!=Op::SetContainsString&&pred.op!=Op::SetNotContainsString&&pred.op!=Op::StrContains&&pred.op!=Op::StrNotContains)||
           (action.op!=Op::Add&&action.op!=Op::Sub)||action.d!=action.a||
           (inc.op!=Op::AddLoopLess&&inc.op!=Op::AddJump)||inc.c!=0||
           inc.d!=inc.a||inc.d!=test.a||inc.d!=get.b||
           code[6].op!=Op::Jump||code[6].d!=0||code[7].op!=Op::Halt)return false;
        if(regs[test.a].wide()||regs[test.b].wide()||regs[inc.b].wide()||regs[action.d].wide()||regs[action.b].wide())return false;
        if(bindings[test.a]||bindings[test.b]||bindings[inc.b]||bindings[action.b]||
           string_bindings[get.a]||string_bindings[get.d]||string_bindings[move.d])return false;
        if(test.a==test.b||inc.b==test.a||inc.b==test.b||action.d==test.a||action.d==test.b||action.d==inc.b||action.d==action.b||
           action.b==test.a||get.a==get.d||get.a==move.d||get.d==move.d||
           regs[test.a].small.value!=0||regs[inc.b].small.value!=1)return false;
        auto& source=strings[get.a].value;
        const size_t total=string_group_count(source);
        if(total>static_cast<size_t>(INT64_MAX)||regs[test.b].small.value!=static_cast<int64_t>(total))return false;
        const bool set=pred.op==Op::SetContainsString||pred.op==Op::SetNotContainsString;
        const bool positive=pred.op==Op::SetContainsString||pred.op==Op::StrContains;
        if(!set&&(pred.a==get.d||pred.a==move.d))return false;
        int64_t value=regs[action.d].small.value, step=regs[action.b].small.value, last;
        // A conservative bound proves every partial sum fits int64. Otherwise
        // let the normal typed engine handle promotion without replay.
        if(action.op==Op::Sub){if(step==INT64_MIN)return false;step=-step;}
        int64_t delta;if(__builtin_mul_overflow(step,static_cast<int64_t>(total),&delta)||
                         __builtin_add_overflow(value,delta,&last))return false;
        std::array<unsigned char,128> member{};
        if(set){
            auto table=collections[pred.a];
            if(table->type_id!=LVSId::Set)return false;
            const auto view=clvs_sequence(table);
            if(view.size()>128||view.size()>source.size())return false;
            for(const auto& item:view){if(item->type_id!=LVSId::String)continue;const auto& text=item->sread();if(text.size()==1&&static_cast<unsigned char>(text[0])<128)member[static_cast<unsigned char>(text[0])]=1;}
        }else{
            for(unsigned char c:strings[pred.a].value)if(c<128)member[c]=1;
        }
        // No callback, writes or scope resolution occur here; every character
        // group is visited once, including Unicode groups.
        bool changed=false;
        for(size_t pos=0;pos<source.size();){
            size_t end=pos+1;while(end<source.size()&&(static_cast<unsigned char>(source[end])&0xc0)==0x80)++end;const size_t width=end-pos;
            const unsigned char c=static_cast<unsigned char>(source[pos]);
            bool present;
            if(width==1&&c<128)present=member[c]!=0;
            else {auto part=source.substr(pos,width);present=set?clvs_set_find_string(collections[pred.a],part)!=clvs_missing:strings[pred.a].value.find(part)!=string::npos;}
            if(present==positive){value+=step;changed=true;}pos=end;
        }
        regs[action.d].set(value);if(changed)dirty[action.d]=1;
        tight_executed=true;return true;
#else
        return false;
#endif
    }
    template<bool Controlled>
    LUMINO_HOT bool execute_small(size_t& pc){
#if defined(__GNUC__) || defined(__clang__)
        if(pc!=0)return false;
        for(auto& r:regs)if(r.wide())return false;
        for(const auto& i:code)switch(i.op){
        case Op::Move:case Op::Add:case Op::Sub:case Op::Mul:case Op::MulAddHint:case Op::MulAddModHint:case Op::AddModHint:case Op::AddJump:case Op::AddLoopLess:case Op::Nop:case Op::Mod:case Op::FloorDiv:case Op::BitAnd:case Op::BitOr:case Op::BitXor:
        case Op::Less:case Op::LessEq:case Op::Greater:case Op::GreaterEq:case Op::Eq:case Op::Ne:case Op::Jump:case Op::Halt:case Op::ReturnValue:
        case Op::BoolMove:case Op::BoolNot:case Op::BoolFalseJump:case Op::BoolTrueJump:
        case Op::IntToFloat:case Op::MathUnary:
        case Op::FloatMove:case Op::FloatAdd:case Op::FloatSub:case Op::FloatMul:case Op::FloatDiv:case Op::FloatNeg:
        case Op::FloatLess:case Op::FloatLessEq:case Op::FloatGreater:case Op::FloatGreaterEq:case Op::FloatEq:case Op::FloatNe:
        case Op::MixedCompare:case Op::RatioII:case Op::RatioIF:case Op::RatioFI:break;
        case Op::StrMove:case Op::StrConcat:case Op::StrClear:case Op::StrAppendInt:
        case Op::StrAppendFloat:case Op::StrAppendBool:case Op::StrLen:case Op::StrEq:case Op::StrNe:break;
        case Op::ListGetAddHint:case Op::ListGetInt:if(!(packed_lists[i.a]&&packed_lists[i.a]->packed)&&!(packed_tuples[i.a]&&packed_tuples[i.a]->packed))return false;break;
        case Op::ListLen:case Op::PointerGetInt:case Op::PointerSetInt:break;
        case Op::ListPopInt:if(!packed_lists[i.a]||!packed_lists[i.a]->packed)return false;break;
        case Op::ListSetInt:case Op::ListAppendInt:if(!packed_lists[i.d]||!packed_lists[i.d]->packed)return false;break;
        case Op::DictGetAddHint:case Op::DictGetNumeric:case Op::DictContainsInt:case Op::DictNotContainsInt:case Op::SetContainsInt:case Op::SetNotContainsInt:if(!packed_tables[i.a]||!packed_tables[i.a]->packed)return false;break;
        case Op::DictSetNumeric:case Op::SetAddInt:if(!packed_tables[i.d]||!packed_tables[i.d]->packed)return false;break;
        default:return false;}
        vector<int64_t> values;values.reserve(regs.size());for(auto& r:regs)values.push_back(r.small.value);
#if defined(__SIZEOF_INT128__)
        // Positive divisor reciprocal, guarded by its actual register value.
        // The estimated quotient is exact or one below the true quotient.
        vector<uint64_t> reciprocals;
        for(const auto& i:code)if(i.op==Op::Mod||i.op==Op::FloorDiv){
            if(reciprocals.empty())reciprocals.resize(values.size());
            auto d=values[i.b];if(d>1)reciprocals[i.b]=static_cast<uint64_t>((__uint128_t(1)<<64)/static_cast<uint64_t>(d));
        }
#endif
        auto sync=[&](){for(size_t j=0;j<regs.size();++j){if(bindings[j]&&regs[j].small.value!=values[j])dirty[j]=1;regs[j].small.value=values[j];}};
        auto write=[&](size_t j,int64_t v){values[j]=v;};
        auto divmod=[&](const Instruction& i,int64_t& result){
            const auto x=values[i.a],y=values[i.b];
#if defined(__SIZEOF_INT128__)
            if(x>=0&&y>1&&y==regs[i.b].small.value){
                uint64_t q=static_cast<uint64_t>((__uint128_t(static_cast<uint64_t>(x))*reciprocals[i.b])>>64);
                uint64_t m=static_cast<uint64_t>(x)-q*static_cast<uint64_t>(y);
                if(m>=static_cast<uint64_t>(y)){m-=static_cast<uint64_t>(y);++q;}
                result=static_cast<int64_t>(i.op==Op::Mod?m:q);return true;
            }
#endif
            if(!y||(x==INT64_MIN&&y==-1))return false;
            auto q=x/y,m=x%y;if(m!=0&&((m<0)!=(y<0))){--q;m+=y;}
            result=i.op==Op::Mod?m:q;return true;
        };
        auto index=[&](int64_t j,size_t n,size_t& pos){if(j<0)j+=static_cast<int64_t>(n);if(j<0||static_cast<uint64_t>(j)>=n)return false;pos=static_cast<size_t>(j);return true;};
        try{for(;;){if constexpr(Controlled)task_control::tick();size_t cur=pc;const auto& i=code[pc++];int64_t x,y,r;size_t pos;
            switch(i.op){
            case Op::Halt:sync();return true;
            case Op::ReturnValue:sync();capture_return(i);return true;
            case Op::Jump:pc=i.d;break;
            case Op::Move:write(i.d,values[i.a]);break;
            case Op::Add:if(__builtin_add_overflow(values[i.a],values[i.b],&r)){sync();pc=cur;return false;}write(i.d,r);break;
            case Op::AddJump:if(__builtin_add_overflow(values[i.a],values[i.b],&r)){sync();pc=cur;return false;}write(i.d,r);pc=i.c;break;
            case Op::AddLoopLess:{if(__builtin_add_overflow(values[i.a],values[i.b],&r)){sync();pc=cur;return false;}write(i.d,r);const auto& test=code[i.c];pc=values[test.a]<values[test.b]?i.c+1:test.d;break;}
            case Op::Nop:break;
            case Op::Sub:if(__builtin_sub_overflow(values[i.a],values[i.b],&r)){sync();pc=cur;return false;}write(i.d,r);break;
            case Op::Mul:if(__builtin_mul_overflow(values[i.a],values[i.b],&r)){sync();pc=cur;return false;}write(i.d,r);break;
            case Op::MulAddHint:case Op::MulAddModHint:case Op::AddModHint:{
                const auto* add=&i;
                if(i.op!=Op::AddModHint){
                    if(__builtin_mul_overflow(values[i.a],values[i.b],&r)){sync();pc=cur;return false;}
                    write(i.d,r);add=&code[pc];cur=pc++;
                    if constexpr(Controlled)task_control::tick();
                }
                if(__builtin_add_overflow(values[add->a],values[add->b],&r)){sync();pc=cur;return false;}
                write(add->d,r);
                if(i.op!=Op::MulAddHint){
                    cur=pc;const auto& mod=code[pc++];
                    if constexpr(Controlled)task_control::tick();
                    if(!divmod(mod,r)){sync();pc=cur;return false;}
                    write(mod.d,r);
                }
                break;
            }
            case Op::Mod:case Op::FloorDiv:if(!divmod(i,r)){sync();pc=cur;return false;}write(i.d,r);break;
            case Op::BitAnd:write(i.d,values[i.a]&values[i.b]);break;case Op::BitOr:write(i.d,values[i.a]|values[i.b]);break;case Op::BitXor:write(i.d,values[i.a]^values[i.b]);break;
            case Op::Less:if(values[i.a]>=values[i.b])pc=i.d;break;case Op::LessEq:if(values[i.a]>values[i.b])pc=i.d;break;
            case Op::Greater:if(values[i.a]<=values[i.b])pc=i.d;break;case Op::GreaterEq:if(values[i.a]<values[i.b])pc=i.d;break;
            case Op::Eq:if(values[i.a]!=values[i.b])pc=i.d;break;case Op::Ne:if(values[i.a]==values[i.b])pc=i.d;break;
            case Op::IntToFloat:floats[i.d].value=static_cast<double>(values[i.a]);float_dirty[i.d]=1;break;
            case Op::MathUnary:floats[i.d].value=math_functions[i.c](floats[i.a].value);float_dirty[i.d]=1;break;
            case Op::FloatMove:floats[i.d].value=floats[i.a].value;float_dirty[i.d]=1;break;
            case Op::FloatAdd:floats[i.d].value=floats[i.a].value+floats[i.b].value;float_dirty[i.d]=1;break;
            case Op::FloatSub:floats[i.d].value=floats[i.a].value-floats[i.b].value;float_dirty[i.d]=1;break;
            case Op::FloatMul:floats[i.d].value=floats[i.a].value*floats[i.b].value;float_dirty[i.d]=1;break;
            case Op::FloatNeg:floats[i.d].value=-floats[i.a].value;float_dirty[i.d]=1;break;
            case Op::FloatDiv:{
                double a=floats[i.a].value,b=floats[i.b].value;
                if(b==0.0)throw Error("ZeroDivisionError: division by zero");
                floats[i.d].value=a/b;float_dirty[i.d]=1;break;
            }
            case Op::RatioII:case Op::RatioIF:case Op::RatioFI:{
                bool xi=i.op!=Op::RatioFI,yi=i.op!=Op::RatioIF;
                auto exact=[](int64_t n){return n>=-9007199254740992LL&&n<=9007199254740992LL;};
                if((xi&&!exact(values[i.a]))||(yi&&!exact(values[i.b]))){sync();pc=cur;return false;}
                double a=xi?static_cast<double>(values[i.a]):floats[i.a].value;
                double b=yi?static_cast<double>(values[i.b]):floats[i.b].value;
                if(b==0.0)throw Error("ZeroDivisionError: division by zero");
                floats[i.d].value=a/b;float_dirty[i.d]=1;break;
            }
            case Op::FloatLess:case Op::FloatLessEq:case Op::FloatGreater:case Op::FloatGreaterEq:case Op::FloatEq:case Op::FloatNe:{
                double a=floats[i.a].value,b=floats[i.b].value;
                if(!std::isfinite(a)||!std::isfinite(b))throw Error("NCV comparing");
                bool yes=i.op==Op::FloatLess?a<b:i.op==Op::FloatLessEq?!(b<a):i.op==Op::FloatGreater?b<a:i.op==Op::FloatGreaterEq?!(a<b):i.op==Op::FloatEq?a==b:a!=b;
                if(!yes)pc=i.d;break;
            }
            case Op::MixedCompare:{
                int c=compare_int_float(values[i.a],floats[i.b].value);
                if(i.c&8)c=-c;
                unsigned k=i.c&7;bool yes=k==0?c<0:k==1?c<=0:k==2?c>0:k==3?c>=0:k==4?c==0:c!=0;
                if(!yes)pc=i.d;break;
            }
            case Op::BoolMove:case Op::BoolNot:bools[i.d].value=i.op==Op::BoolMove?bools[i.a].value:!bools[i.a].value;bool_dirty[i.d]=1;break;
            case Op::BoolFalseJump:if(!bools[i.a].value)pc=i.d;break;case Op::BoolTrueJump:if(bools[i.a].value)pc=i.d;break;
            case Op::StrMove:case Op::StrConcat:execute_string(i);break;
            case Op::StrClear:strings[i.d].value.clear();string_written(i.d,0);break;
            case Op::StrAppendInt:{auto old=strings[i.d].value.size();append_small_int(strings[i.d].value,values[i.a]);string_ascii_appended(i.d,old);break;}
            case Op::StrAppendFloat:{auto old=strings[i.d].value.size();strings[i.d].value+=float_text(floats[i.a].value);string_ascii_appended(i.d,old);break;}
            case Op::StrAppendBool:{auto old=strings[i.d].value.size();strings[i.d].value+=bools[i.a].value?"TRUE":"FALSE";string_ascii_appended(i.d,old);break;}
            case Op::StrLen:write(i.d,static_cast<int64_t>(string_length(i.a)));break;
            case Op::StrEq:if(strings[i.a].value!=strings[i.b].value)pc=i.d;break;
            case Op::StrNe:if(strings[i.a].value==strings[i.b].value)pc=i.d;break;
            case Op::ListGetAddHint:{auto l=packed_lists[i.a];if(!l||!index(values[i.b],l->native_values.size(),pos)){sync();pc=cur;return false;}
                auto old=l->native_values.get(pos);const auto& add=code[pc];auto rhs=add.b==i.d?old:values[add.b];
                if(__builtin_add_overflow(old,rhs,&r)){sync();pc=cur;return false;}
                write(i.d,old);write(add.d,r);l->native_values.set(pos,r);pc+=2;
                if(pc<code.size()&&code[pc].op==Op::ListGetInt&&code[pc].a==i.a&&code[pc].b==i.b){write(code[pc].d,r);++pc;}
                break;}
            case Op::ListGetInt:{auto l=packed_lists[i.a];auto t=packed_tuples[i.a];size_t n=l?l->native_values.size():t->native_length;if(!index(values[i.b],n,pos)){sync();pc=cur;return false;}write(i.d,l?l->native_values.get(pos):t->native_values.get(pos));break;}
            case Op::PointerGetInt:{auto value=systcm_types::pointer(integer_pointers[i.a])->read(integer_small(values[i.b]));
                if(value->type_id==LVSId::SmallInt){write(i.d,value->small_value());break;}
                sync();unbox_int(regs[i.d],value);dirty[i.d]=1;return false;}
            case Op::PointerSetInt:{systcm_types::pointer(integer_pointers[i.d])->write(integer_small(values[i.a]),integer_small(values[i.b]));break;}
            case Op::ListLen:{auto l=packed_lists[i.a];auto t=packed_tuples[i.a];
                    write(i.d,static_cast<int64_t>(l?l->native_values.size():t?t->native_length:clvs_collection_size(collections[i.a])));break;}
            case Op::ListPopInt:{auto l=packed_lists[i.a];if(l->native_values.empty()){sync();pc=cur;return false;}write(i.d,l->native_values.pop_back());break;}
            case Op::ListSetInt:{auto l=packed_lists[i.d];if(!index(values[i.a],l->native_values.size(),pos)){sync();pc=cur;return false;}l->native_values.set(pos,values[i.b]);break;}
            case Op::ListAppendInt:packed_lists[i.d]->native_values.push_back(values[i.a]);break;
            case Op::DictGetAddHint:{
                auto p=packed_tables[i.a]->value_ptr(values[i.b]);if(!p){sync();pc=cur;return false;}
                auto old=*p;const auto& add=code[pc];auto rhs=add.b==i.d?old:values[add.b];
                if(__builtin_add_overflow(old,rhs,&r)){sync();pc=cur;return false;}
                write(i.d,old);write(add.d,r);*p=r;pc+=2;
                // An immediate read of the same key can reuse the new value.
                if(pc<code.size()&&code[pc].op==Op::DictGetNumeric&&code[pc].a==i.a&&code[pc].b==i.b){write(code[pc].d,r);++pc;}
                break;}
            case Op::DictGetNumeric:{auto p=packed_tables[i.a];if(!p->get(values[i.b],r)){sync();pc=cur;return false;}write(i.d,r);break;}
            case Op::DictSetNumeric:packed_tables[i.d]->put(values[i.a],values[i.b]);break;
            case Op::SetAddInt:packed_tables[i.d]->put(values[i.a],0);break;
            case Op::DictContainsInt:case Op::DictNotContainsInt:case Op::SetContainsInt:case Op::SetNotContainsInt:{bool yes=packed_tables[i.a]->contains_key(values[i.b]);if(yes!=(i.op==Op::SetContainsInt||i.op==Op::DictContainsInt))pc=i.d;break;}
            default:sync();pc=cur;return false;
            }
        }}catch(...){sync();throw;}
#else
        return false;
#endif
    }
    template<bool Controlled>
    LUMINO_HOT void execute_impl(){
        if constexpr(Controlled)task_control::poll();
        size_t pc=0;if(try_tight_loop<Controlled>(pc))return;if(!Controlled&&typed_cache_allowed&&(try_modulo_return()||try_group_count()))return;if(pc==0&&try_strided_loop<Controlled>(pc))return;if(execute_small<Controlled>(pc))return;
        for(;;){
            if constexpr(Controlled)task_control::tick();
            const auto& ins=code[pc++];
            switch(ins.op){
            case Op::Move:
                if(ins.d!=ins.a){if(regs[ins.a].wide())regs[ins.d].set(regs[ins.a].value());else regs[ins.d].set(regs[ins.a].small.value);}
                dirty[ins.d]=1;break;
            case Op::AddModHint:case Op::Add:basic_arithmetic<Op::Add>(regs[ins.d],regs[ins.a],regs[ins.b]);dirty[ins.d]=1;break;
            case Op::Sub:basic_arithmetic<Op::Sub>(regs[ins.d],regs[ins.a],regs[ins.b]);dirty[ins.d]=1;break;
            case Op::MulAddHint:case Op::MulAddModHint:case Op::Mul:basic_arithmetic<Op::Mul>(regs[ins.d],regs[ins.a],regs[ins.b]);dirty[ins.d]=1;break;
            case Op::AddLoopLess:case Op::AddJump:basic_arithmetic<Op::Add>(regs[ins.d],regs[ins.a],regs[ins.b]);dirty[ins.d]=1;pc=ins.c;break;
            case Op::Nop:break;
            case Op::Mod:case Op::FloorDiv:case Op::BitAnd:case Op::BitOr:case Op::BitXor:
                arithmetic(ins.op,regs[ins.d],regs[ins.a],regs[ins.b]);dirty[ins.d]=1;break;
            case Op::ListGetAddHint:case Op::ListGetInt:{auto pl=packed_lists[ins.a];auto pt=packed_tuples[ins.a];
                if(pl&&pl->packed){regs[ins.d].set(pl->native_values.get(list_index(regs[ins.b],pl->native_values.size())));dirty[ins.d]=1;break;}
                if(pt&&pt->packed){regs[ins.d].set(pt->native_values.get(list_index(regs[ins.b],pt->native_length)));dirty[ins.d]=1;break;}
                auto items=clvs_sequence(collections[ins.a]);unbox_int(regs[ins.d],items[list_index(regs[ins.b],items.size())]);dirty[ins.d]=1;break;}
            case Op::PointerGetInt:{auto value=systcm_types::pointer(integer_pointers[ins.a])->read(box_int(regs[ins.b]));unbox_int(regs[ins.d],value);dirty[ins.d]=1;break;}
            case Op::PointerSetInt:{systcm_types::pointer(integer_pointers[ins.d])->write(box_int(regs[ins.a]),box_int(regs[ins.b]));break;}
            case Op::ListLen:regs[ins.d].set(static_cast<int64_t>(clvs_collection_size(collections[ins.a])));dirty[ins.d]=1;break;
            case Op::ListPopInt:{auto pl=packed_lists[ins.a];
                if(clvs_collection_size(collections[ins.a])==0)throw TypedPopError(static_cast<int>(ins.b));
                if(pl&&pl->packed)regs[ins.d].set(pl->native_values.pop_back());
                else unbox_int(regs[ins.d],clvs_boxed_pop(collections[ins.a]));dirty[ins.d]=1;break;}
            case Op::ListSetInt:{auto pl=packed_lists[ins.d];if(pl&&pl->packed&&!regs[ins.b].wide()){pl->native_values.set(list_index(regs[ins.a],pl->native_values.size()),regs[ins.b].small.value);break;}auto& items=collections[ins.d]->a();items[list_index(regs[ins.a],items.size())]=box_int(regs[ins.b]);break;}
            case Op::ListAppendInt:{auto pl=packed_lists[ins.d];if(pl&&pl->packed&&!regs[ins.a].wide())pl->native_values.push_back(regs[ins.a].small.value);else collections[ins.d]->a().push_back(box_int(regs[ins.a]));break;}
            case Op::SetAddInt:if(auto ph=packed_tables[ins.d];ph&&ph->packed&&!regs[ins.a].wide()){ph->put(regs[ins.a].small.value,0);break;}if(regs[ins.a].wide())clvs_set_add(collections[ins.d],box_int(regs[ins.a]));else clvs_set_add_small(collections[ins.d],regs[ins.a].small.value);break;
            case Op::SetContainsInt:case Op::SetNotContainsInt:{bool yes;if(auto ph=packed_tables[ins.a];ph&&ph->packed&&!regs[ins.b].wide())yes=ph->contains_key(regs[ins.b].small.value);else yes=(regs[ins.b].wide()?clvs_set_find(collections[ins.a],box_int(regs[ins.b])):clvs_set_find_small(collections[ins.a],regs[ins.b].small.value))!=clvs_missing;if(yes!=(ins.op==Op::SetContainsInt))pc=ins.d;break;}
            case Op::DictContainsInt:case Op::DictNotContainsInt:{
                auto v=collections[ins.a];auto& k=regs[ins.b];bool yes;
                if(auto p=packed_tables[ins.a];p&&p->packed&&!k.wide())yes=p->contains_key(k.small.value);
                else yes=(k.wide()?clvs_dict_find(v,box_int(k)):clvs_dict_find_small(v,k.small.value))!=clvs_missing;
                if(yes!=(ins.op==Op::DictContainsInt))pc=ins.d;break;}
            case Op::SetContainsString:case Op::SetNotContainsString:{
                bool yes=clvs_set_find_string(collections[ins.a],strings[ins.b].value)!=clvs_missing;
                if(yes!=(ins.op==Op::SetContainsString))pc=ins.d;break;}
            case Op::StrContains:case Op::StrNotContains:{
                bool yes=strings[ins.a].value.find(strings[ins.b].value)!=string::npos;
                if(yes!=(ins.op==Op::StrContains))pc=ins.d;break;}
            case Op::DictContainsString:case Op::DictNotContainsString:{
                bool yes=clvs_dict_find_string(collections[ins.a],strings[ins.b].value)!=clvs_missing;
                if(yes!=(ins.op==Op::DictContainsString))pc=ins.d;break;}
            case Op::ListContainsInt:case Op::ListNotContainsInt:{
                bool yes;auto& key=regs[ins.b];auto pl=packed_lists[ins.a];auto pt=packed_tuples[ins.a];
                if(pl&&pl->packed&&!key.wide())yes=pl->native_values.contains(key.small.value);
                else if(pt&&pt->packed&&!key.wide()){yes=pt->native_values.contains(key.small.value);}
                else yes=contains(collections[ins.a],box_int(key));
                if(yes!=(ins.op==Op::ListContainsInt))pc=ins.d;break;}
            case Op::DictGetAddHint:case Op::DictGetNumeric:{auto v=collections[ins.a];auto& k=regs[ins.b];if(!k.wide())if(auto p=packed_tables[ins.a];p&&p->packed){int64_t value;if(!p->get(k.small.value,value))throw Error("KeyError: "+to_string(k.small.value));regs[ins.d].set(value);dirty[ins.d]=1;break;}auto pos=k.wide()?clvs_dict_find(v,box_int(k)):clvs_dict_find_small(v,k.small.value);if(pos==clvs_missing)throw Error("KeyError: "+show(box_int(k)));unbox_int(regs[ins.d],clvs_dict_entries(v)[pos].second);dirty[ins.d]=1;break;}
            case Op::DictSetNumeric:if(!regs[ins.a].wide()&&!regs[ins.b].wide())if(auto p=packed_tables[ins.d];p&&p->packed){p->put(regs[ins.a].small.value,regs[ins.b].small.value);break;}if(regs[ins.a].wide())dictput(collections[ins.d],box_int(regs[ins.a]),box_int(regs[ins.b]));else clvs_dict_put_small(collections[ins.d],regs[ins.a].small.value,box_int(regs[ins.b]));break;
            case Op::DictGetAddStringHint:{
                auto v=collections[ins.a];const auto& key=strings[ins.b].value;
                auto pos=clvs_dict_find_string(v,key);if(pos==clvs_missing)throw Error("KeyError: "+key);
                auto& cell=clvs_dict_entries(v)[pos].second;
                unbox_int(regs[ins.d],cell);dirty[ins.d]=1;
                const auto& add=code[pc];basic_arithmetic<Op::Add>(regs[add.d],regs[add.a],regs[add.b]);dirty[add.d]=1;
                cell=box_int(regs[add.d]);pc+=2;
                if(pc<code.size()&&code[pc].op==Op::DictGetInt&&code[pc].a==ins.a&&code[pc].b==ins.b){unbox_int(regs[code[pc].d],cell);dirty[code[pc].d]=1;++pc;}
                break;
            }
            case Op::DictGetInt:{
                auto v=collections[ins.a];const auto& key=strings[ins.b].value;
                auto pos=clvs_dict_find_string(v,key);if(pos==clvs_missing)throw Error("KeyError: "+key);
                unbox_int(regs[ins.d],clvs_dict_entries(v)[pos].second);dirty[ins.d]=1;break;
            }
            case Op::DictSetInt:{
                clvs_dict_put_string(collections[ins.d],strings[ins.a].value,box_int(regs[ins.b]));break;
            }
            case Op::StrMove:case Op::StrConcat:case Op::StrTrim:case Op::StrLTrim:case Op::StrRTrim:case Op::StrUpper:case Op::StrLower:case Op::StrCapitalize:case Op::StrSwapcase:case Op::StrReplace:case Op::StrEncode64:case Op::StrEncode64Url:case Op::StrEncodeHex:
                execute_string(ins);break;
            case Op::ListGetString:{auto a=clvs_sequence(collections[ins.a]);strings[ins.d].value=a[list_index(regs[ins.b],a.size())]->sread();string_written(ins.d);break;}
            case Op::ListAppendString:collections[ins.d]->a().push_back(text(strings[ins.a].value));break;
            case Op::ListSetString:{auto& a=collections[ins.d]->a();a[list_index(regs[ins.a],a.size())]=text(strings[ins.b].value);break;}
            case Op::StrGetChar:{const auto& value=strings[ins.a].value;auto& dst=strings[ins.d].value;
                const auto& index=string_index(ins.a);
                if(index.kind==1){auto j=list_index(regs[ins.b],value.size());char ch=value[j];dst.assign(1,ch);}
                else {auto j=list_index(regs[ins.b],index.length);auto start=index.byte_offset(j,value.size()),width=index.byte_width(j,value.size());dst.assign(value,start,width);}
                string_written(ins.d);break;}
            case Op::StrClear:strings[ins.d].value.clear();string_written(ins.d,0);break;
            case Op::StrAppendInt:{
                auto& dest=strings[ins.d].value;const auto& value=regs[ins.a];auto old=dest.size();
                if(value.wide())dest+=value.value().str();
                else append_small_int(dest,value.small.value);
                string_ascii_appended(ins.d,old);break;
            }
            case Op::StrAppendFloat:{auto old=strings[ins.d].value.size();strings[ins.d].value+=float_text(floats[ins.a].value);string_ascii_appended(ins.d,old);break;}
            case Op::StrAppendBool:{auto old=strings[ins.d].value.size();strings[ins.d].value+=bools[ins.a].value?"TRUE":"FALSE";string_ascii_appended(ins.d,old);break;}
            case Op::StrLen:{regs[ins.d].set(static_cast<int64_t>(string_length(ins.a)));dirty[ins.d]=1;break;}
            case Op::StrFind:case Op::StrRFind:{
                const auto& s=strings[ins.a].value;const auto& p=strings[ins.b].value;
                auto found=ins.op==Op::StrFind?s.find(p):s.rfind(p);
                if(found==string::npos)regs[ins.d].set(int64_t(-1));else if(found<=static_cast<uint64_t>(INT64_MAX))regs[ins.d].set(static_cast<int64_t>(found));else regs[ins.d].set(cpp_int(found));
                dirty[ins.d]=1;break;
            }
            case Op::IntToFloat:{auto& r=regs[ins.a];floats[ins.d].value=r.wide()?r.value().convert_to<double>():static_cast<double>(r.small.value);float_dirty[ins.d]=1;break;}
            case Op::MathUnary:floats[ins.d].value=math_functions[ins.c](floats[ins.a].value);float_dirty[ins.d]=1;break;
            case Op::FloatAdd:floats[ins.d].value=floats[ins.a].value+floats[ins.b].value;float_dirty[ins.d]=1;break;
            case Op::FloatNeg:floats[ins.d].value=-floats[ins.a].value;float_dirty[ins.d]=1;break;
            case Op::FloatSub:floats[ins.d].value=floats[ins.a].value-floats[ins.b].value;float_dirty[ins.d]=1;break;
            case Op::FloatMul:floats[ins.d].value=floats[ins.a].value*floats[ins.b].value;float_dirty[ins.d]=1;break;
            case Op::RatioII:case Op::RatioIF:case Op::RatioFI:{
                bool xi=ins.op!=Op::RatioFI,yi=ins.op!=Op::RatioIF;
                auto small_exact=[](const Reg& r){return !r.wide()&&r.small.value>=-9007199254740992LL&&r.small.value<=9007199254740992LL;};
                if((!xi||small_exact(regs[ins.a]))&&(!yi||small_exact(regs[ins.b]))){
                    double x=xi?static_cast<double>(regs[ins.a].small.value):floats[ins.a].value;
                    double y=yi?static_cast<double>(regs[ins.b].small.value):floats[ins.b].value;
                    if(y==0.0)throw Error("ZeroDivisionError: division by zero");floats[ins.d].value=x/y;
                }else{auto x=xi?box_int(regs[ins.a]):num(floats[ins.a].value);auto y=yi?box_int(regs[ins.b]):num(floats[ins.b].value);floats[ins.d].value=exact_division(x,y);}
                float_dirty[ins.d]=1;break;
            }
            case Op::FloatMove:case Op::FloatDiv:{
                double x=floats[ins.a].value,y=floats[ins.b].value;
                if(ins.op==Op::FloatDiv&&y==0.0)throw Error("ZeroDivisionError: division by zero");
                floats[ins.d].value=ins.op==Op::FloatMove?x:x/y;
                float_dirty[ins.d]=1;break;
            }
            case Op::FloatLess:case Op::FloatLessEq:case Op::FloatGreater:case Op::FloatGreaterEq:case Op::FloatEq:case Op::FloatNe:{
                double x=floats[ins.a].value,y=floats[ins.b].value;
                if(!std::isfinite(x)||!std::isfinite(y))throw Error("NCV comparing");
                bool yes=ins.op==Op::FloatLess?x<y:ins.op==Op::FloatLessEq?!(y<x):ins.op==Op::FloatGreater?y<x:ins.op==Op::FloatGreaterEq?!(x<y):ins.op==Op::FloatEq?x==y:x!=y;
                if(!yes)pc=ins.d;break;
            }
            case Op::MixedCompare:{
                auto& r=regs[ins.a];double f=floats[ins.b].value;
                int c=r.wide()?compare_int_float(r.value(),f):compare_int_float(r.small.value,f);
                if(ins.c&8)c=-c;
                unsigned k=ins.c&7;bool yes=k==0?c<0:k==1?c<=0:k==2?c>0:k==3?c>=0:k==4?c==0:c!=0;
                if(!yes)pc=ins.d;break;
            }
            case Op::BoolMove:case Op::BoolNot:bools[ins.d].value=ins.op==Op::BoolMove?bools[ins.a].value:!bools[ins.a].value;bool_dirty[ins.d]=1;break;
            case Op::BoolFalseJump:if(!bools[ins.a].value)pc=ins.d;break;
            case Op::BoolTrueJump:if(bools[ins.a].value)pc=ins.d;break;
            case Op::Jump:pc=ins.d;break;
            case Op::Halt:return;
            case Op::ReturnValue:capture_return(ins);return;
            case Op::StrEq:if(strings[ins.a].value!=strings[ins.b].value)pc=ins.d;break;
            case Op::StrNe:if(strings[ins.a].value==strings[ins.b].value)pc=ins.d;break;
            case Op::Less:if(compare(regs[ins.a],regs[ins.b])>=0)pc=ins.d;break;
            case Op::LessEq:if(compare(regs[ins.a],regs[ins.b])>0)pc=ins.d;break;
            case Op::Greater:if(compare(regs[ins.a],regs[ins.b])<=0)pc=ins.d;break;
            case Op::GreaterEq:if(compare(regs[ins.a],regs[ins.b])<0)pc=ins.d;break;
            case Op::Eq:if(compare(regs[ins.a],regs[ins.b])!=0)pc=ins.d;break;
            case Op::Ne:if(compare(regs[ins.a],regs[ins.b])==0)pc=ins.d;break;
            default:{
                throw Error("invalid typed LumVM opcode");

            }
            }
        }
    }
    void execute(){
        // Select the cancellation-aware kernel once. The normal main-thread
        // path contains no per-op TLS load or poll branch.
        if(task_control::current)execute_impl<true>();
        else execute_impl<false>();
    }
};
#undef LUMINO_HOT
// A small thread-local, bounded cache of genuinely typed scalar plans.
// Never holds scopes, binding addresses, values or native callbacks between
// invocations. Every external register is revalidated and rebound at entry.
struct ScalarPlanCache {
    weak_ptr<Recipe> recipe;
    unique_ptr<Plan> plan;
    struct External {size_t id;string name,type;bool constant;unsigned bank;};
    vector<External> externals;
    vector<int64_t> integer_initial;
    vector<double> float_initial;
    vector<bool> bool_initial;
    static bool scalar_tree(const R& n){
        if(!n)return true;
        if(n->k()=="call"||n->k()=="each"||n->k()=="index"||n->k()=="attr"||n->k()=="str"||n->k()=="format")return false;
        for(const auto& x:n->a())if(!scalar_tree(x))return false;
        return true;
    }
    static unique_ptr<ScalarPlanCache> capture(const R& recipe,unique_ptr<Plan>& p){
        if(!p->collections.empty()||!p->integer_pointers.empty()||!p->strings.empty()||!p->math_functions.empty()||!scalar_tree(recipe)||p->regs.size()>128||p->code.size()>512)return {};
        auto c=make_unique<ScalarPlanCache>();c->recipe=recipe;
        auto extract=[&](const auto& names,const auto& bindings,unsigned bank){
            for(size_t j=0;j<bindings.size();++j)if(bindings[j]){
                auto found=find_if(names.begin(),names.end(),[&](const auto& x){return x.second==j;});
                if(found==names.end()||p->lookup(found->first)!=bindings[j])return false;
                c->externals.push_back({j,found->first,bindings[j]->type,bindings[j]->constant,bank});
            }
            return true;
        };
        if(!extract(p->slots,p->bindings,0)||!extract(p->float_slots,p->float_bindings,1)||!extract(p->bool_slots,p->bool_bindings,2))return {};
        for(const auto& v:p->regs){if(v.wide())return {};c->integer_initial.push_back(v.small.value);}
        for(const auto& v:p->floats)c->float_initial.push_back(v.value);
        for(const auto& v:p->bools)c->bool_initial.push_back(v.value);
        for(const auto& e:c->externals){if(e.bank==0)c->integer_initial[e.id]=0;else if(e.bank==1)c->float_initial[e.id]=0;else c->bool_initial[e.id]=false;}
        c->plan=std::move(p);return c;
    }
    void detach(){
        plan->context.reset();plan->inline_lookup={};plan->returned.reset();
        for(auto& r:plan->regs)if(r.wide())r.set(int64_t(0));
        fill(plan->bindings.begin(),plan->bindings.end(),nullptr);
        fill(plan->float_bindings.begin(),plan->float_bindings.end(),nullptr);
        fill(plan->bool_bindings.begin(),plan->bool_bindings.end(),nullptr);
    }
    bool rebind(const S& scope){
        auto& p=*plan;p.context=scope;
        for(size_t j=0;j<p.regs.size();++j){p.regs[j].set(integer_initial[j]);p.dirty[j]=0;}
        for(size_t j=0;j<p.floats.size();++j){p.floats[j].value=float_initial[j];p.float_dirty[j]=0;}
        for(size_t j=0;j<p.bools.size();++j){p.bools[j].value=bool_initial[j];p.bool_dirty[j]=0;}
        p.tight_executed=false;p.returned.reset();
        for(const auto& e:externals){
            auto b=p.lookup(e.name);
            if(!b||!b->v||b->type!=e.type||b->constant!=e.constant){detach();return false;}
            if(e.bank==0){if(!b->v->is_integer()){detach();return false;}p.bindings[e.id]=b;Plan::unbox_int(p.regs[e.id],b->v);}
            else if(e.bank==1){if(b->v->type_id!=LVSId::Float){detach();return false;}p.float_bindings[e.id]=b;p.floats[e.id].value=b->v->d();}
            else{if(b->v->type_id!=LVSId::Bool){detach();return false;}p.bool_bindings[e.id]=b;p.bools[e.id].value=b->v->b();}
        }
        return true;
    }
};
inline bool finish_typed(Plan& p,uint64_t* tight_count,V* returned){
    try{p.execute();}catch(...){p.flush();throw;}
    p.flush();if(tight_count&&p.tight_executed)++*tight_count;
    if(p.returned){if(returned)*returned=std::move(p.returned);else throw Jump{"return","",std::move(p.returned)};}
    return true;
}
inline bool try_loop(R n,S s,bool smanip_ready,InlineLookup inliner={},uint64_t* tight_count=nullptr,V* returned=nullptr,bool reuse_scalar=false){
    // Strict opt-in for the Typed mode. The Optimized and Generic modes
    // retain their former dispatch and numeric kernel choices.
    const bool reuse=reuse_scalar&&!task_control::current;
    if(!reuse){Plan p(s,smanip_ready,std::move(inliner));if(!p.compile(n))return false;return finish_typed(p,tight_count,returned);}
    static thread_local map<const Recipe*,unique_ptr<ScalarPlanCache>> cache;
    auto found=cache.find(n.get());
    if(found!=cache.end()){
        bool bound=false;try{bound=found->second->recipe.lock()==n&&found->second->rebind(s);}catch(...){found->second->detach();cache.erase(found);throw;}
        if(bound){
            auto& c=*found->second;
            try{bool result=finish_typed(*c.plan,tight_count,returned);c.detach();return result;}catch(...){c.detach();throw;}
        }
        cache.erase(found);
    }
    auto p=make_unique<Plan>(s,smanip_ready,std::move(inliner));p->typed_cache_allowed=true;
    if(!p->compile(n))return false;
    if(auto c=ScalarPlanCache::capture(n,p)){
        if(cache.size()>=64)cache.clear();
        auto& inserted=*cache.emplace(n.get(),std::move(c)).first->second;
        try{bool result=finish_typed(*inserted.plan,tight_count,returned);inserted.detach();return result;}catch(...){inserted.detach();throw;}
    }
    return finish_typed(*p,tight_count,returned);
}
}
