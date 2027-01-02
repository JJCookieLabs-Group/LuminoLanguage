#pragma once
#include <boost/container/small_vector.hpp>
// Static local-register program. This compiler consumes AST only at the
// existing compilation boundary; the runtime executes detached instructions.
namespace lvm_local {
enum class Type:uint8_t{Any,Int,Bool,Float,String,Char,List,IntList,Set,Tuple,Dict,Bytes,Void,Unsupported};
inline Type type(const string& s){
    if(s=="any")return Type::Any;if(s=="int")return Type::Int;if(s=="bool")return Type::Bool;
    if(s=="float")return Type::Float;if(s=="string"||s=="str")return Type::String;if(s=="char")return Type::Char;
    if(s=="lst")return Type::List;if(s=="lst:int")return Type::IntList;if(s=="set")return Type::Set;if(s=="tuple")return Type::Tuple;
    if(s=="dct")return Type::Dict;if(s=="bytes")return Type::Bytes;if(s=="VOID"||s=="void")return Type::Void;
    return Type::Unsupported;
}
inline const char* spelling(Type t){switch(t){
case Type::Int:return "int";case Type::Bool:return "bool";case Type::Float:return "float";case Type::String:return "string";
case Type::Char:return "char";case Type::List:return "lst";case Type::IntList:return "lst:int";case Type::Set:return "set";case Type::Tuple:return "tuple";
case Type::Dict:return "dct";case Type::Bytes:return "bytes";case Type::Void:return "VOID";default:return "any";}}
// Frame-owned packed list temporaries. Any escape materializes exactly
// one ordinary list, preserving aliasing for all references to the temp.
struct NativeTemp {
    boost::container::small_vector<int64_t,16> values;
    mutable V materialized;
    V box() const{
        if(!materialized)materialized=gc_make<LVSCompactIntList>(vector<int64_t>(values.begin(),values.end()));
        return materialized;
    }
};
enum class Kind:uint8_t{Unset,Void,Int,Bool,Float,Object,NativeList};
struct Cell {
    Kind kind=Kind::Unset;int64_t integer=0;double real=0;V object;NativeTemp* temporary=nullptr;
    void put_int(int64_t x){object.reset();integer=x;kind=Kind::Int;}
    void put_bool(bool x){object.reset();integer=x;kind=Kind::Bool;}
    void put_float(double x){object.reset();real=x;kind=Kind::Float;}
    void put_void(){object.reset();kind=Kind::Void;}
    void put_native(NativeTemp* t){object.reset();temporary=t;kind=Kind::NativeList;}
    void put(V v){switch(v->type_id){
    case LVSId::SmallInt:put_int(v->small_value());break;case LVSId::Bool:put_bool(v->b());break;
    case LVSId::Float:put_float(v->d());break;case LVSId::Void:put_void();break;
    case LVSId::Unset:object.reset();kind=Kind::Unset;break;default:object=std::move(v);kind=Kind::Object;break;}}
    V box() const {switch(kind){
    case Kind::Int:return integer_small(integer);case Kind::Bool:return make_lumino_bool(integer!=0);
    case Kind::Float:return num(real);case Kind::Void:return val();case Kind::Object:return object;case Kind::NativeList:return temporary->box();
    default:throw Error("uninitialized local variable");}}
    bool truthy() const {switch(kind){
    case Kind::Int:case Kind::Bool:return integer!=0;case Kind::Float:return real!=0;case Kind::Void:return false;
    case Kind::Object:return truth(object);case Kind::NativeList:return temporary->materialized?truth(temporary->materialized):!temporary->values.empty();default:throw Error("uninitialized local variable");}}
    void coerce(const Cell& src,Type t){
        if(src.kind==Kind::Unset){object.reset();kind=Kind::Unset;return;}
        if(t==Type::Any||(t==Type::Int&&src.kind==Kind::Int)||(t==Type::Bool&&src.kind==Kind::Bool)||
          (t==Type::Float&&src.kind==Kind::Float)||(t==Type::Void&&src.kind==Kind::Void)||(t==Type::List&&src.kind==Kind::NativeList)){*this=src;return;}
        if(t==Type::Float&&src.kind==Kind::Int){put_float(static_cast<double>(src.integer));return;}
        if(src.kind==Kind::Object){auto id=src.object->type_id;if(
           (t==Type::Int&&id==LVSId::BigInt)||(t==Type::List&&id==LVSId::List)||(t==Type::Set&&id==LVSId::Set)||
           (t==Type::String&&id==LVSId::String)||(t==Type::Tuple&&id==LVSId::Tuple)||(t==Type::Dict&&id==LVSId::Dict)||
           (t==Type::Bytes&&id==LVSId::Bytes)){*this=src;return;}}
        put(check(src.box(),spelling(t)));
    }
};
enum class Op:uint8_t{Const,Move,Binary,Not,Neg,Jump,JumpFalse,JumpTrue,BranchCompare,BranchModZero,BranchStringSet,
    Call,Member,External,Index,List,Dict,SetIndex,EachStart,EachNext,EachCollectionStart,EachCollectionNext,AppendEach,CountEach,Stride,LoopStart,ScanReturn,UniqueList,LiteralCount,WeightedCount,Nop,Return};
enum class Bin:uint8_t{Add,Sub,Mul,Mod,FloorDiv,Div,Eq,Ne,Lt,Le,Gt,Ge,In,NotIn,BitAnd,BitOr,BitXor,Unsupported};
inline Bin bin(const string& s){
    if(s=="+")return Bin::Add;if(s=="-")return Bin::Sub;if(s=="*")return Bin::Mul;if(s=="%")return Bin::Mod;
    if(s=="/%")return Bin::FloorDiv;if(s=="/")return Bin::Div;if(s=="==")return Bin::Eq;if(s=="!=")return Bin::Ne;
    if(s=="<")return Bin::Lt;if(s=="<=")return Bin::Le;if(s==">")return Bin::Gt;if(s==">=")return Bin::Ge;
    if(s=="in")return Bin::In;if(s=="NOT in")return Bin::NotIn;if(s=="BAND")return Bin::BitAnd;if(s=="BOR")return Bin::BitOr;
    if(s=="XOR")return Bin::BitXor;return Bin::Unsupported;
}
inline const char* spelling(Bin b){static const char* names[]={"+","-","*","%","/%","/","==","!=","<","<=",">",">=","in","NOT in","BAND","BOR","XOR"};return names[static_cast<unsigned>(b)];}
struct Ins{Op op;uint16_t d=0,a=0,b=0,c=0;Bin binary=Bin::Unsupported;uint16_t jump=0;int line=0;};
struct Site{string name;vector<uint16_t> args;bool member=false,requires_builtin_set=false;string math_receiver;};
struct Stride{uint16_t counter,limit,accumulator;int64_t step;Bin condition,operation;uint16_t value;};
struct Scan {uint16_t counter,limit,left,right,result;int64_t step;Bin condition,predicate;bool modulo;};
struct CharTable{std::array<unsigned char,256> ascii{};vector<string> multi;};
struct WeightedChars{std::array<int64_t,256> ascii{};vector<pair<string,int64_t>> multi;int64_t other=0;};
// A fresh list that cannot escape may run a guarded length/sort/index
// pipeline in native storage. Pattern is based on dataflow, not names.
struct RankPipeline {
    uint16_t call_site,input;Bin length_test;int64_t length_bound;
    Cell early_return;bool rank_from_length;int64_t rank_offset;
};
struct LongScalarLoop{uint16_t limit_param=UINT16_MAX;int64_t start=0,limit=0,step=0;Bin condition=Bin::Unsupported;};
struct Code{
    vector<Ins> ins;vector<Type> types;vector<Cell> constants;
    vector<Site> sites;vector<string> externals;vector<LongScalarLoop> long_scalar_loops;vector<Stride> strides;vector<Scan> scans;vector<CharTable> char_tables;vector<WeightedChars> weighted_chars;
    size_t arity=0;Type result=Type::Any;optional<pair<uint16_t,Type>> direct_unique;bool acyclic=true,scalar_leaf=false;optional<RankPipeline> rank_pipeline;
};
inline bool int_literal(const N& n,int64_t& x){
    if(!n)return false;
    if(n->k()=="un"&&n->a().size()==1&&(n->t=="-"||n->t=="+")){if(!int_literal(n->a()[0],x)||x==INT64_MIN)return false;if(n->t=="-")x=-x;return true;}
    if(n->k()!="num"||n->t.find_first_not_of("0123456789")!=string::npos||n->t.empty())return false;
    auto b=parseint(n->t);if(b<INT64_MIN||b>INT64_MAX)return false;x=b.convert_to<int64_t>();return true;
}
#if defined(LUMINO_COMPACT_BUILD) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("Os")
#endif
struct Compiler {
    Code code;map<string,uint16_t> slots;bool failed=false;bool substantive=false;bool extended_collection=false,collection_iteration=false,list_pop=false;int source_line=0;
    vector<vector<pair<string,optional<uint16_t>>>> lexical;
    struct Loop {vector<size_t> breaks,continues;string kind;};
    vector<Loop> loops;
    uint16_t slot(Type t=Type::Any){if(code.types.size()>=192){failed=true;return 0;}code.types.push_back(t);return static_cast<uint16_t>(code.types.size()-1);}
    optional<uint16_t> find_local(const string& n)const{auto it=slots.find(n);if(it==slots.end())return {};return it->second;}
    void begin(){lexical.emplace_back();}
    void end(){for(auto it=lexical.back().rbegin();it!=lexical.back().rend();++it){if(it->second)slots[it->first]=*it->second;else slots.erase(it->first);}lexical.pop_back();}
    uint16_t declare(const string& n,Type t){
        if(t==Type::Unsupported){failed=true;return 0;}
        auto& scope=lexical.back();for(auto& it:scope)if(it.first==n){failed=true;return 0;}
        scope.emplace_back(n,find_local(n));auto d=slot(t);slots[n]=d;return d;
    }
    void emit(Ins i){if(code.ins.size()>=1024)failed=true;else{i.line=i.line?i.line:source_line;code.ins.push_back(i);}}
    size_t jump(Op o,uint16_t a=0){size_t p=code.ins.size();emit({o,0,a});return p;}
    void patch(size_t p,size_t dst){if(p>=code.ins.size()||dst>1024){failed=true;return;}code.ins[p].jump=static_cast<uint16_t>(dst);}
    uint16_t constant(Cell c){auto d=slot();auto a=static_cast<uint16_t>(code.constants.size());code.constants.push_back(std::move(c));emit({Op::Const,d,a});return d;}
    uint16_t expression(const N& n){
        if(failed)return 0;if(!n){Cell c;c.put_void();return constant(std::move(c));}
        const auto& k=n->k();const auto& a=n->a();
        if(k=="name"){if(auto s=find_local(n->t))return *s;auto d=slot();auto i=static_cast<uint16_t>(code.externals.size());code.externals.push_back(n->t);emit({Op::External,d,i});return d;}
        if(k=="num"||k=="str"||k=="literal"||k=="format"){
            Cell c;
            if(k=="num"){if(n->t.find_first_of(".eE")==string::npos)c.put(integer(parseint(n->t)));else c.put_float(parse_float(n->t));}
            else if(k=="literal"){if(n->t=="TRUE"||n->t=="FALSE")c.put_bool(n->t=="TRUE");else c.put_void();}
            else if(k=="str")c.put(text(n->t));
            else{string v;for(auto& x:a){if(x->k()!="str"){failed=true;return 0;}v+=x->t;}c.put(text(std::move(v)));}
            return constant(std::move(c));
        }
        if(k=="un"&&a.size()==1){auto x=expression(a[0]);if(n->t=="+")return x;auto d=slot();if(n->t=="-"||n->t=="NOT"||n->t=="!")emit({n->t=="-"?Op::Neg:Op::Not,d,x});else failed=true;return d;}
        if(k=="bin"&&a.size()==2){
            auto x=expression(a[0]);auto d=slot();
            if(n->t=="AND"||n->t=="OR"){
                emit({Op::Not,d,x});emit({Op::Not,d,d});
                auto j=jump(n->t=="AND"?Op::JumpFalse:Op::JumpTrue,d);
                auto y=expression(a[1]);emit({Op::Not,d,y});emit({Op::Not,d,d});patch(j,code.ins.size());return d;
            }
            auto y=expression(a[1]);auto b=bin(n->t);if(b==Bin::Unsupported)failed=true;emit({Op::Binary,d,x,y,0,b});return d;
        }
        if(k=="index"&&a.size()==2){auto x=expression(a[0]),y=expression(a[1]),d=slot();emit({Op::Index,d,x,y});return d;}
        if(k=="lst"||k=="dct"){if(k=="dct")extended_collection=true;Site site;for(auto& x:a)site.args.push_back(expression(x));auto i=static_cast<uint16_t>(code.sites.size());code.sites.push_back(std::move(site));auto d=slot();emit({k=="lst"?Op::List:Op::Dict,d,i});return d;}
        if(k=="call"&&!a.empty()){
            Site site;auto f=a[0];uint16_t receiver=0;bool member=f->k()=="attr";
            if(member){
                static const set<string> allowed={"len","sort","reverse","append","pop","contains","isqrt","sqrt"};
                if(f->a().size()!=1||!allowed.count(f->t)){failed=true;return 0;}
                receiver=expression(f->a()[0]);site.name=f->t;if(f->t=="pop"){extended_collection=true;list_pop=true;}
                auto rt=code.types[receiver];
                bool sequence=(rt==Type::List||rt==Type::IntList)||rt==Type::Set||rt==Type::Tuple||rt==Type::Dict||rt==Type::Bytes||rt==Type::String;
                bool math=(f->t=="isqrt"||f->t=="sqrt")&&f->a()[0]->k()=="name"&&!find_local(f->a()[0]->t);site.member=true;if(math)site.math_receiver=f->a()[0]->t;
                if(!math&&!(sequence&&(f->t=="len"||f->t=="contains"||((rt==Type::List||rt==Type::IntList)&&(f->t=="sort"||f->t=="append"||f->t=="pop"))||
                    (((rt==Type::List||rt==Type::IntList)||rt==Type::Set)&&f->t=="reverse")))){failed=true;return 0;}
            }else if(f->k()=="name"&&f->t!="function"&&!find_local(f->t)){site.name=f->t;}
            else{failed=true;return 0;}
            for(size_t j=1;j<a.size();++j){if(a[j]->k()=="named"){failed=true;return 0;}site.args.push_back(expression(a[j]));}
            auto i=static_cast<uint16_t>(code.sites.size());code.sites.push_back(std::move(site));auto d=slot();emit({member?Op::Member:Op::Call,d,i,receiver});return d;
        }
        failed=true;return 0;
    }
    // Pure disjunctions of equality against string literals can be checked
    // with an exact membership table. No expressions with side effects or
    // dynamic operands are accepted.
    bool literal_disjunction(const N& n,optional<uint16_t>& source,CharTable& table,size_t& count){
        if(!n||n->k()!="bin"||n->a().size()!=2)return false;
        auto a=n->a()[0],b=n->a()[1];
        if(n->t=="OR")return literal_disjunction(a,source,table,count)&&literal_disjunction(b,source,table,count);
        if(n->t!="==")return false;
        if((a->k()=="str"||a->k()=="format")&&b->k()=="name")std::swap(a,b);
        if(a->k()!="name")return false;
        string str;
        if(b->k()=="str")str=b->t;
        else if(b->k()=="format"){for(const auto& part:b->a()){if(part->k()!="str")return false;str+=part->t;}}
        else return false;
        auto slot=find_local(a->t);
        if(!slot||(code.types[*slot]!=Type::Char&&code.types[*slot]!=Type::String)||(source&&*source!=*slot))return false;
        source=*slot;
        if(str.size()==1)table.ascii[static_cast<unsigned char>(str[0])]=1;else table.multi.push_back(str);
        ++count;return true;
    }
    size_t condition(const N& n){
        if(n&&n->k()=="bin"&&n->a().size()==2){
            if(n->t=="OR"){
                optional<uint16_t> src;CharTable table;size_t count=0;
                if(literal_disjunction(n,src,table,count)&&src&&count>=2){
                    auto id=static_cast<uint16_t>(code.char_tables.size());code.char_tables.push_back(std::move(table));
                    auto pos=code.ins.size();emit({Op::BranchStringSet,0,*src,id});return pos;
                }
            }
            auto b=bin(n->t);auto x=n->a()[0],y=n->a()[1];
            int64_t zero;
            if((b==Bin::Eq||b==Bin::Ne)&&x->k()=="bin"&&x->t=="%"&&x->a().size()==2&&int_literal(y,zero)&&zero==0){
                auto l=expression(x->a()[0]),r=expression(x->a()[1]);auto pos=code.ins.size();emit({Op::BranchModZero,0,l,r,0,b});return pos;
            }
            if(b>=Bin::Eq&&b<=Bin::Ge){auto l=expression(x),r=expression(y);auto pos=code.ins.size();emit({Op::BranchCompare,0,l,r,0,b});return pos;}
        }
        return jump(Op::JumpFalse,expression(n));
    }
    bool each(const N& n){
        auto& a=n->a();if(a.size()!=3||a[2]->a().size()!=1)return false;
        auto d=a[0];if(d->names.size()!=1)return false;auto t=type(d->names[0]);if(t==Type::Unsupported)return false;
        auto b=a[2]->a()[0];
        // General snapshot-copy fusion: target is a known list, item does not escape.
        if(b->k()=="expr"&&b->a().size()==1){auto c=b->a()[0];if(c->k()=="call"&&c->a().size()==2){
            auto f=c->a()[0],item=c->a()[1];if(f->k()=="attr"&&f->t=="append"&&f->a().size()==1&&f->a()[0]->k()=="name"&&
                f->a()[0]->t!=d->t&&item->k()=="name"&&item->t==d->t){auto dst=find_local(f->a()[0]->t);
                if(dst&&code.types[*dst]==Type::List){auto src=expression(a[1]);emit({Op::AppendEach,*dst,src,static_cast<uint16_t>(t)});return !failed;}}
        }}
        // Count matching UTF-8 groups, in one native pass. Scope and mutation
        // are irrelevant because the only effect is incrementing a local int.
        if((t==Type::Char||t==Type::String||t==Type::Any)&&a[1]->k()=="name"&&b->k()=="if"&&b->a().size()==2&&b->a()[1]->a().size()==1){
            auto src=find_local(a[1]->t);auto test=b->a()[0],add=b->a()[1]->a()[0];
            if(src&&code.types[*src]==Type::String&&test&&test->k()=="bin"&&(test->t=="in"||test->t=="NOT in")&&test->a().size()==2&&
                test->a()[0]->k()=="name"&&test->a()[0]->t==d->t&&test->a()[1]->k()=="name"&&test->a()[1]->t!=d->t&&
                add->k()=="assign"&&add->t=="+="&&add->a().size()==2&&add->a()[0]->k()=="name"&&add->a()[0]->t!=d->t){
                auto target=find_local(test->a()[1]->t),dst=find_local(add->a()[0]->t);int64_t inc;
                if(target&&dst&&code.types[*dst]==Type::Int&&(code.types[*target]==Type::Set||code.types[*target]==Type::String)&&
                    int_literal(add->a()[1],inc)&&inc==1){emit({Op::CountEach,*dst,*src,*target,0,bin(test->t)});return true;}
            }
        }
        return false;
    }
    bool stride(const N& n,uint16_t counter){
        auto& a=n->a();if(a[1]->k()!="bin"||a[1]->a().size()!=2||a[3]->a().size()!=1||a[2]->k()!="assign"||a[2]->a().size()!=2)return false;
        auto cond=bin(a[1]->t);if(cond!=Bin::Lt&&cond!=Bin::Le&&cond!=Bin::Gt&&cond!=Bin::Ge)return false;
        auto x=a[1]->a()[0],y=a[1]->a()[1],up=a[2],body=a[3]->a()[0];
        if(x->k()!="name"||x->t!=a[0]->t||up->a()[0]->k()!="name"||up->a()[0]->t!=x->t||body->k()!="assign"||body->a().size()!=2||body->a()[0]->k()!="name")return false;
        int64_t step;if(!int_literal(up->a()[1],step)||step==INT64_MIN)return false;
        if(up->t=="-=")step=-step;else if(up->t!="+=")return false;
        if((cond==Bin::Lt||cond==Bin::Le)?step<=0:step>=0)return false;
        auto dst=find_local(body->a()[0]->t);if(!dst||*dst==counter||code.types[*dst]!=Type::Int||code.types[counter]!=Type::Int)return false;
        auto op=body->t=="+="?Bin::Add:body->t=="-="?Bin::Sub:body->t=="*="?Bin::Mul:Bin::Unsupported;if(op==Bin::Unsupported)return false;
        auto valid=[&](const N& v,bool bound)->bool{int64_t i;if(int_literal(v,i))return true;if(v->k()!="name")return false;auto slot=find_local(v->t);return slot&&code.types[*slot]==Type::Int&&(!bound||(*slot!=*dst&&*slot!=counter));};
        if(!valid(y,true)||!valid(body->a()[1],false))return false;
        auto limit=expression(y),value=expression(body->a()[1]);uint16_t j=static_cast<uint16_t>(code.strides.size());
        code.strides.push_back({counter,limit,*dst,step,cond,op,value});Ins ins{Op::Stride,j};ins.line=body->line;emit(ins);return !failed;
    }
    bool scan(const N& n,uint16_t counter){
        auto& a=n->a();if(a[1]->k()!="bin"||a[1]->a().size()!=2||a[3]->a().size()!=1||a[2]->k()!="assign"||a[2]->a().size()!=2)return false;
        auto cond=bin(a[1]->t);if(cond!=Bin::Lt&&cond!=Bin::Le&&cond!=Bin::Gt&&cond!=Bin::Ge)return false;
        auto x=a[1]->a()[0],y=a[1]->a()[1],up=a[2],body=a[3]->a()[0];
        if(code.types[counter]!=Type::Int||x->k()!="name"||x->t!=a[0]->t||up->a()[0]->k()!="name"||up->a()[0]->t!=x->t||
           body->k()!="if"||body->a().size()!=2||body->a()[1]->a().size()!=1)return false;
        int64_t step;if(!int_literal(up->a()[1],step)||step==INT64_MIN)return false;
        if(up->t=="-=")step=-step;else if(up->t!="+=")return false;
        if((cond==Bin::Lt||cond==Bin::Le)?step<=0:step>=0)return false;
        auto test=body->a()[0],ret=body->a()[1]->a()[0];
        if(!test||test->k()!="bin"||test->a().size()!=2||ret->k()!="jump"||ret->t!="return"||ret->a().size()>1)return false;
        auto pred=bin(test->t);if(pred<Bin::Eq||pred>Bin::Ge)return false;
        auto l=test->a()[0],r=test->a()[1];bool modulo=false;int64_t z;
        if((pred==Bin::Eq||pred==Bin::Ne)&&l->k()=="bin"&&l->t=="%"&&l->a().size()==2&&int_literal(r,z)&&z==0){modulo=true;r=l->a()[1];l=l->a()[0];}
        auto valid=[&](const N& v,bool bound)->bool{int64_t i;if(int_literal(v,i))return true;if(v->k()!="name")return false;auto s=find_local(v->t);return s&&code.types[*s]==Type::Int&&(!bound||*s!=counter);};
        if(!valid(y,true)||!valid(l,false)||!valid(r,false))return false;
        if(!ret->a().empty()){auto v=ret->a()[0];int64_t i;bool simple=v->k()=="literal"||int_literal(v,i)||(v->k()=="name"&&find_local(v->t));if(!simple)return false;}
        auto limit=expression(y),left=expression(l),right=expression(r),result=expression(ret->a().empty()?nullptr:ret->a()[0]);uint16_t j=static_cast<uint16_t>(code.scans.size());
        code.scans.push_back({counter,limit,left,right,result,step,cond,pred,modulo});Ins ins{Op::ScanReturn,j};ins.line=body->line;emit(ins);return !failed;
    }
    // A rough dispatch cost hint, never a semantic transformation. Only
    // raw counted scalar loops with statically known start/stride and a
    // literal or parameter limit are candidates for the tight typed backend.
    void remember_long_scalar_loop(const N& n){
        const auto& a=n->a();if(n->k()!="for"||a.size()!=4||
          a[0]->k()!="decl"||a[0]->a().size()!=1||a[1]->k()!="bin"||a[1]->a().size()!=2||
          a[2]->k()!="assign"||a[2]->a().size()!=2)return;
        auto cond=bin(a[1]->t);if(cond!=Bin::Lt&&cond!=Bin::Le&&cond!=Bin::Gt&&cond!=Bin::Ge)return;
        auto x=a[1]->a()[0],y=a[1]->a()[1],up=a[2];
        if(x->k()!="name"||x->t!=a[0]->t||up->a()[0]->k()!="name"||up->a()[0]->t!=x->t)return;
        LongScalarLoop h;h.condition=cond;
        if(!int_literal(a[0]->a()[0],h.start)||!int_literal(up->a()[1],h.step)||h.step==INT64_MIN)return;
        if(up->t=="-=")h.step=-h.step;else if(up->t!="+=")return;
        if((cond==Bin::Lt||cond==Bin::Le)?h.step<=0:h.step>=0)return;
        if(!int_literal(y,h.limit)){
            if(y->k()!="name")return;auto p=find_local(y->t);
            if(!p||*p>=code.arity||code.types[*p]!=Type::Int)return;h.limit_param=*p;
        }
        code.long_scalar_loops.push_back(h);
    }
    bool weighted_each(const N& n,uint16_t source){
        const auto& a=n->a();const auto& body=a[2]->a();
        if(body.size()!=1||body[0]->k()!="if")return false;
        const auto& branches=body[0]->a();
        if(branches.size()<2||branches.size()%2!=0)return false;
        WeightedChars table;std::array<bool,256> assigned{};optional<uint16_t> dst;
        const auto& item=a[0]->t;
        for(size_t j=0;j<branches.size();j+=2){
            const auto& action=branches[j+1]->a();
            if(action.size()!=1||action[0]->k()!="assign"||action[0]->a().size()!=2)return false;
            const auto& lhs=action[0]->a()[0];int64_t step;
            if(lhs->k()!="name"||lhs->t==item||!int_literal(action[0]->a()[1],step))return false;
            auto target=find_local(lhs->t);
            if(!target||code.types[*target]!=Type::Int||(dst&&*dst!=*target))return false;
            dst=target;
            if(action[0]->t=="-="){if(step==INT64_MIN)return false;step=-step;}
            else if(action[0]->t!="+=")return false;
            if(!branches[j]){
                if(j+2!=branches.size())return false;
                table.other=step;break;
            }
            function<bool(const N&)> collect=[&](const N& test){
                if(!test||test->k()!="bin"||test->a().size()!=2)return false;
                auto l=test->a()[0],r=test->a()[1];
                if(test->t=="OR")return collect(l)&&collect(r);
                if(test->t!="==")return false;
                if((l->k()=="str"||l->k()=="format")&&r->k()=="name")swap(l,r);
                if(l->k()!="name"||l->t!=item)return false;
                string key;
                if(r->k()=="str")key=r->t;
                else if(r->k()=="format"){for(const auto& part:r->a()){if(part->k()!="str")return false;key+=part->t;}}
                else return false;
                if(key.size()==1){auto c=static_cast<unsigned char>(key[0]);if(!assigned[c]){assigned[c]=true;table.ascii[c]=step;}}
                else if(none_of(table.multi.begin(),table.multi.end(),[&](const auto& x){return x.first==key;}))table.multi.emplace_back(key,step);
                return true;
            };
            if(!collect(branches[j]))return false;
        }
        if(!dst)return false;
        for(size_t j=0;j<assigned.size();++j)if(!assigned[j])table.ascii[j]=table.other;
        auto id=static_cast<uint16_t>(code.weighted_chars.size());code.weighted_chars.push_back(std::move(table));
        emit({Op::WeightedCount,*dst,source,id});return true;
    }
    void statement(const N& n){
        if(failed)return;struct LineGuard{int& value;int saved;~LineGuard(){value=saved;}} guard{source_line,source_line};if(n->line)source_line=n->line;auto k=n->k();const auto& a=n->a();
        if(k=="pass")return;
        if(k=="decl"){
            substantive=true;if(n->names.size()!=1||a.size()!=1){failed=true;return;}
            auto t=type(n->names[0]);if(lexical.size()>1&&(t==Type::List||t==Type::IntList||t==Type::Dict))extended_collection=true;if(t==Type::Unsupported||(lexical.size()>1&&t!=Type::Int&&t!=Type::Bool&&t!=Type::Float&&t!=Type::List&&t!=Type::IntList&&t!=Type::Dict)){failed=true;return;}auto v=expression(a[0]),d=declare(n->t,t);emit({Op::Move,d,v});return;
        }
        if(k=="assign"&&a.size()==2&&a[0]->k()=="name"){
            auto d=find_local(a[0]->t);if(!d){failed=true;return;}auto src=expression(a[1]);if(n->t=="="){emit({Op::Move,*d,src});return;}
            auto b=bin(n->t.substr(0,n->t.size()-1));if(b==Bin::Unsupported){failed=true;return;}
            // Write directly to local destination; the runtime coerces all assignments.
            emit({Op::Binary,*d,*d,src,1,b});return;
        }
        if(k=="assign"&&n->t=="="&&a.size()==2&&a[0]->k()=="index"&&a[0]->a().size()==2&&a[0]->a()[0]->k()=="name"){
            auto base=find_local(a[0]->a()[0]->t);
            if(!base||(code.types[*base]!=Type::List&&code.types[*base]!=Type::IntList&&code.types[*base]!=Type::Dict)){failed=true;return;}
            extended_collection=true;
            // Match the ordinary bytecode: evaluate the RHS before receiver and key.
            auto rhs=expression(a[1]);auto key=expression(a[0]->a()[1]);
            emit({Op::SetIndex,rhs,*base,key});return;
        }
        if(k=="expr"&&a.size()==1){expression(a[0]);return;}
        if(k=="jump"){
            if(n->t=="return"&&a.size()<=1){auto d=expression(a.empty()?nullptr:a[0]);emit({Op::Return,d});return;}
            if((n->t=="break"||n->t=="continue")&&a.empty()){
                for(auto it=loops.rbegin();it!=loops.rend();++it)if(n->u.empty()||n->u==it->kind){auto j=jump(Op::Jump);(n->t=="break"?it->breaks:it->continues).push_back(j);return;}
            }failed=true;return;
        }
        if(k=="if"){vector<size_t> ends;for(size_t i=0;i<a.size();i+=2){auto j=a[i]?condition(a[i]):size_t(-1);block(a[i+1]);if(j!=size_t(-1)){if(i+2<a.size())ends.push_back(jump(Op::Jump));patch(j,code.ins.size());}}
            for(auto j:ends)patch(j,code.ins.size());return;}
        if(k=="each"){
            substantive=true;if(each(n))return;
            if(a.size()!=3||a[0]->names.size()!=1||a[1]->k()!="name"){failed=true;return;}
            auto src=find_local(a[1]->t);auto t=type(a[0]->names[0]);
            if(!src){failed=true;return;}
            auto source_type=code.types[*src];bool str=source_type==Type::String&&(t==Type::Char||t==Type::String||t==Type::Any);
            bool collection=(source_type==Type::List||source_type==Type::IntList||source_type==Type::Dict||source_type==Type::Tuple||source_type==Type::Set||source_type==Type::Bytes)&&t!=Type::Unsupported;
            if(!str&&!collection){failed=true;return;}if(collection){extended_collection=true;collection_iteration=true;}
            if(str&&weighted_each(n,*src))return;
            begin();auto snapshot=slot(str?Type::String:Type::List),cursor=slot(Type::Int);
            emit({str?Op::EachStart:Op::EachCollectionStart,snapshot,*src,cursor});
            auto item=declare(a[0]->t,t);emit({Op::LoopStart});
            auto top=code.ins.size();emit({str?Op::EachNext:Op::EachCollectionNext,item,snapshot,cursor});
            loops.push_back({{}, {}, "for"});block(a[2]);
            auto back=jump(Op::Jump);patch(back,top);auto done=code.ins.size();patch(top,done);
            for(auto j:loops.back().breaks)patch(j,done);for(auto j:loops.back().continues)patch(j,top);
            loops.pop_back();end();return;
        }
        if(k=="for"||k=="while"){
            substantive=true;bool f=k=="for";begin();
            if(f){statement(a[0]);auto counter=find_local(a[0]->t);if(counter&&(stride(n,*counter)||scan(n,*counter))){end();return;}remember_long_scalar_loop(n);}
            emit({Op::LoopStart});size_t top=code.ins.size(),test=condition(a[f?1:0]);loops.push_back({{}, {}, k});
            block(a[f?3:1]);size_t update=code.ins.size();if(f)statement(a[2]);auto back=jump(Op::Jump);patch(back,top);
            auto done=code.ins.size();patch(test,done);
            for(auto j:loops.back().breaks)patch(j,done);for(auto j:loops.back().continues)patch(j,f?update:top);loops.pop_back();end();return;
        }
        failed=true;
    }
    void block(const N& n){begin();for(auto& s:n->a())statement(s);end();}
    void fuse_ordered_unique(){
        vector<size_t> reads(code.types.size(),0),writes(code.types.size(),0);
        auto read=[&](uint16_t r){if(r<reads.size())++reads[r];};
        auto write=[&](uint16_t r){if(r<writes.size())++writes[r];};
        for(const auto& in:code.ins){switch(in.op){
            case Op::Const:case Op::External:write(in.d);break;
            case Op::Move:case Op::Not:case Op::Neg:read(in.a);write(in.d);break;
            case Op::Binary:case Op::Index:read(in.a);read(in.b);write(in.d);break;
            case Op::SetIndex:read(in.a);read(in.b);read(in.d);break;
            case Op::JumpFalse:case Op::JumpTrue:case Op::BranchStringSet:read(in.a);break;
            case Op::BranchCompare:case Op::BranchModZero:read(in.a);read(in.b);break;
            case Op::Call:case Op::List:case Op::Dict:for(auto x:code.sites[in.a].args)read(x);write(in.d);break;
            case Op::Member:read(in.b);for(auto x:code.sites[in.a].args)read(x);write(in.d);break;
            case Op::AppendEach:read(in.a);read(in.d);break;
            case Op::EachStart:case Op::EachCollectionStart:read(in.a);write(in.d);write(in.b);break;
            case Op::EachNext:case Op::EachCollectionNext:read(in.a);read(in.b);write(in.d);write(in.b);break;
            case Op::CountEach:read(in.a);read(in.b);read(in.d);write(in.d);break;
            case Op::WeightedCount:read(in.a);read(in.d);write(in.d);break;
            case Op::Stride:{auto s=code.strides[in.d];read(s.counter);read(s.limit);read(s.accumulator);read(s.value);write(s.counter);write(s.accumulator);break;}
            case Op::ScanReturn:{auto s=code.scans[in.d];read(s.counter);read(s.limit);read(s.left);read(s.right);read(s.result);write(s.counter);break;}
            case Op::Return:read(in.d);break;default:break;
        }}
        for(size_t p=0;p+4<code.ins.size();++p){
            auto a=code.ins[p],b=code.ins[p+1],c=code.ins[p+2],d=code.ins[p+3],e=code.ins[p+4];
            if(a.op!=Op::Call||b.op!=Op::Move||b.a!=a.d||code.types[b.d]!=Type::Set||
               c.op!=Op::List||d.op!=Op::Move||d.a!=c.d||code.types[d.d]!=Type::List||
               e.op!=Op::AppendEach||e.a!=b.d||e.d!=d.d)continue;
            const auto& call=code.sites[a.a];if(call.name!="set"||call.args.size()!=1||!code.sites[c.a].args.empty())continue;
            if(reads[a.d]!=1||writes[a.d]!=1||reads[b.d]!=1||writes[b.d]!=1||reads[c.d]!=1||writes[c.d]!=1||writes[d.d]!=1)continue;
            bool target=false;
            for(const auto& i:code.ins)if((i.op==Op::Jump||i.op==Op::JumpFalse||i.op==Op::JumpTrue||i.op==Op::BranchCompare||i.op==Op::BranchModZero)&&i.jump>p&&i.jump<=p+4)target=true;
            if(target)continue;
            // Keep the original guarded call site: a shadowed set constructor
            // declines the local program before any effects.
            code.sites[a.a].requires_builtin_set=true;
            code.ins[p]={Op::UniqueList,d.d,call.args[0],e.b};code.ins[p].line=a.line;
            for(size_t j=1;j<=4;++j)code.ins[p+j]={Op::Nop};
            p+=4;
        }
        // A set of literal characters used only for one membership-count
        // loop is an immutable constant. Prebuild its membership table, not
        // any result of the loop, and still visit every input character.
        for(size_t p=0;p+2<code.ins.size();++p){
            auto a=code.ins[p],b=code.ins[p+1],c=code.ins[p+2];
            if(a.op!=Op::Const||b.op!=Op::Call||c.op!=Op::Move||c.a!=b.d||code.types[c.d]!=Type::Set)continue;
            const auto& literal=code.constants[a.a];if(literal.kind!=Kind::Object||literal.object->type_id!=LVSId::String)continue;
            auto& site=code.sites[b.a];if(site.name!="set"||site.args.size()!=1||site.args[0]!=a.d||reads[a.d]!=1||writes[a.d]!=1||reads[b.d]!=1||writes[b.d]!=1||reads[c.d]!=1||writes[c.d]!=1)continue;
            size_t consumer=code.ins.size();
            for(size_t j=p+3;j<code.ins.size();++j)if(code.ins[j].op==Op::CountEach&&code.ins[j].b==c.d){consumer=j;break;}
            if(consumer==code.ins.size())continue;
            // Keep branch destinations stable; the literal construction is
            // pure under the mandatory identity guard.
            bool target=false;
            for(const auto& i:code.ins)if((i.op==Op::Jump||i.op==Op::JumpFalse||i.op==Op::JumpTrue||i.op==Op::BranchCompare||i.op==Op::BranchModZero)&&i.jump>p&&i.jump<=p+2)target=true;
            if(target)continue;
            CharTable table;const auto& str=literal.object->sread();
            for(size_t j=0;j<str.size();){
                size_t k=j+1;while(k<str.size()&&(static_cast<unsigned char>(str[k])&0xc0)==0x80)++k;
                if(k==j+1)table.ascii[static_cast<unsigned char>(str[j])]=1;
                else{auto group=str.substr(j,k-j);if(find(table.multi.begin(),table.multi.end(),group)==table.multi.end())table.multi.push_back(std::move(group));}
                j=k;
            }
            auto index=static_cast<uint16_t>(code.char_tables.size());code.char_tables.push_back(std::move(table));site.requires_builtin_set=true;
            auto& inst=code.ins[consumer];inst.op=Op::LiteralCount;inst.b=index;
            code.ins[p]=code.ins[p+1]=code.ins[p+2]=Ins{Op::Nop};p+=2;
        }
        if(!code.ins.empty()&&code.ins[0].op==Op::UniqueList&&(code.result==Type::List||code.result==Type::Any)){
            const auto& op=code.ins[0];size_t j=1;while(j<code.ins.size()&&code.ins[j].op==Op::Nop)++j;
            if(op.a<code.arity&&(code.types[op.a]==Type::Any||code.types[op.a]==Type::List||code.types[op.a]==Type::Set||code.types[op.a]==Type::Tuple||code.types[op.a]==Type::String||code.types[op.a]==Type::Bytes||code.types[op.a]==Type::Dict)&&j<code.ins.size()&&code.ins[j].op==Op::Return&&code.ins[j].d==op.d)
                code.direct_unique=pair<uint16_t,Type>{op.a,static_cast<Type>(op.b)};
        }
    }
    void find_rank_pipeline(){
        // Match a straight-line, fresh-list consumer. Arbitrary external
        // callees are never replaced: runtime must prove direct_unique.
        auto& v=code.ins;if(v.size()<12||v[0].op!=Op::Call||v[1].op!=Op::Move||v[1].a!=v[0].d||code.types[v[1].d]!=Type::List)return;
        auto& constructor=code.sites[v[0].a];if(constructor.member||constructor.args.size()!=1||constructor.args[0]>=code.arity)return;
        uint16_t list=v[1].d;
        auto method=[&](size_t p,const char* name){return p<v.size()&&v[p].op==Op::Member&&v[p].b==list&&code.sites[v[p].a].name==name&&code.sites[v[p].a].args.empty();};
        if(!method(2,"len")||v[3].op!=Op::Const||code.constants[v[3].a].kind!=Kind::Int||
           v[4].op!=Op::BranchCompare||v[4].a!=v[2].d||v[4].b!=v[3].d||v[4].jump!=7||
           v[5].op!=Op::Const||v[6].op!=Op::Return||v[6].d!=v[5].d||!method(7,"sort"))return;
        auto guard=code.constants[v[5].a];if(guard.kind!=Kind::Void&&guard.kind!=Kind::Int&&guard.kind!=Kind::Bool&&guard.kind!=Kind::Float)return;
        bool from_length=false;int64_t offset;uint16_t rank;size_t p=8;
        if(v[p].op==Op::Const&&code.constants[v[p].a].kind==Kind::Int){offset=code.constants[v[p].a].integer;rank=v[p].d;++p;}
        else if(method(p,"len")&&p+2<v.size()&&v[p+1].op==Op::Const&&code.constants[v[p+1].a].kind==Kind::Int&&
            v[p+2].op==Op::Binary&&(v[p+2].binary==Bin::Add||v[p+2].binary==Bin::Sub)&&v[p+2].a==v[p].d&&v[p+2].b==v[p+1].d){
            offset=code.constants[v[p+1].a].integer;if(v[p+2].binary==Bin::Sub){if(offset==INT64_MIN)return;offset=-offset;}
            from_length=true;rank=v[p+2].d;p+=3;
        }else return;
        if(p+3>=v.size()||v[p].op!=Op::Index||v[p].a!=list||v[p].b!=rank||v[p+1].op!=Op::Return||v[p+1].d!=v[p].d||
           v[p+2].op!=Op::Const||v[p+3].op!=Op::Return||p+4!=v.size())return;
        code.rank_pipeline=RankPipeline{v[0].a,constructor.args[0],v[4].binary,code.constants[v[3].a].integer,guard,from_length,offset};
    }
    shared_ptr<const Code> compile(const N& n,bool allow_leaf=false){
        if(!n||n->k()!="def"||!n->u.empty()||n->names.size()!=1)return {};
        code.result=type(n->names[0]);if(code.result==Type::Unsupported)return {};
        begin();for(auto& p:n->a()[0]->a()){
            if(p->names.size()!=1||!p->a().empty())return {};
            declare(p->t,type(p->names[0]));
        }
        code.arity=code.types.size();if(code.arity>16)return {};
        // Function top-level locals share the parameter lexical scope.
        for(auto& st:n->a()[1]->a())statement(st);
        auto d=expression(nullptr);emit({Op::Return,d});end();
        // Do not displace mature typed collection loops merely because the
        // new local lowering accepts their assignment or literal. The local
        // extension addresses unsupported collection iterators and pops.
        if(extended_collection&&!collection_iteration&&!list_pop)return {};
        if(failed||(!substantive&&!allow_leaf))return {};fuse_ordered_unique();find_rank_pipeline();for(size_t j=0;j<code.ins.size();++j){const auto& i=code.ins[j];if((i.op==Op::Jump||i.op==Op::JumpFalse||i.op==Op::JumpTrue||i.op==Op::BranchCompare||i.op==Op::BranchModZero)&&i.jump<=j)code.acyclic=false;}code.scalar_leaf=code.acyclic&&code.sites.empty()&&code.externals.empty()&&code.types.size()<=32&&
            (code.result==Type::Int||code.result==Type::Bool||code.result==Type::Float)&&
            std::all_of(code.types.begin(),code.types.end(),[](Type t){return t==Type::Int||t==Type::Bool||t==Type::Float||t==Type::Any;})&&
            std::all_of(code.ins.begin(),code.ins.end(),[](const Ins& i){switch(i.op){
                case Op::Const:case Op::Move:case Op::Binary:case Op::Not:case Op::Neg:case Op::Jump:case Op::JumpFalse:
                case Op::JumpTrue:case Op::BranchCompare:case Op::BranchModZero:case Op::Return:case Op::Nop:return true;
                default:return false;}});
        return make_shared<Code>(std::move(code));
    }
};
#if defined(LUMINO_COMPACT_BUILD) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif

} // lvm_local
