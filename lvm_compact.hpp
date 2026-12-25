#include "task_control.hpp"
#pragma once
// Compact speculative scalar loop execution. The public boxed CLVS remains
// unchanged. Only operations on shadow scalar slots and fixed-size list cells
// are accepted. A failed guard has no visible writes; run the legacy plan.
namespace clvs_compact {
using R=lumino_vm::R;
using Interned=pair<const string,size_t>;
struct alignas(8) Value16 {
    LVSId type=LVSId::Void;
    union {int64_t integer;const Interned* str;};
    Value16():integer(0){}
    static Value16 integer_value(int64_t n){Value16 v;v.type=LVSId::SmallInt;v.integer=n;return v;}
    static Value16 boolean(bool b){Value16 v;v.type=LVSId::Bool;v.integer=b;return v;}
    static Value16 string_value(const Interned* s){Value16 v;v.type=LVSId::String;v.str=s;return v;}
    bool truth() const{return type==LVSId::String?!str->first.empty():type!=LVSId::Void&&integer!=0;}
};
static_assert(sizeof(Value16)==16,"CLVS compact scalar layout");
enum class Op:uint8_t {Move,Add,Sub,Mul,Mod,FloorDiv,Less,LessEq,Greater,GreaterEq,Eq,Ne,Branch,Jump,Get,Set,Len,Halt};
struct Ins {Op op;size_t d=0,a=0,b=0;};
struct Slot {Value16 value;Binding* binding=nullptr;LVSId constraint=LVSId::Unset;bool dirty=false;};
struct Sequence {V owner;vector<Value16> values;vector<unsigned char> dirty;};
struct Plan {
    S scope;vector<Slot> slots;map<string,size_t> names;vector<Ins> code;vector<Sequence> sequences;map<string,size_t> collections;
    unordered_map<string,size_t> strings;bool wanted=false;
    explicit Plan(S s):scope(std::move(s)){}
    const Interned* intern(string s){size_t count=0;for(size_t i=0;i<s.size();){++i;while(i<s.size()&&(static_cast<unsigned char>(s[i])&0xc0)==0x80)++i;++count;}
        return &*strings.emplace(std::move(s),count).first;}
    bool unbox(const V& v,Value16& out){switch(v->type_id){
        case LVSId::SmallInt:out=Value16::integer_value(v->small_value());return true;
        case LVSId::Bool:out=Value16::boolean(v->b());return true;
        case LVSId::String:out=Value16::string_value(intern(v->sread()));return true;
        case LVSId::Void:out=Value16();return true;
        default:return false;}}
    V box(const Value16& v){switch(v.type){case LVSId::SmallInt:return integer_small(v.integer);case LVSId::Bool:return make_lumino_bool(v.integer);case LVSId::String:return text(v.str->first);default:return val();}}
    size_t add(Value16 v={},Binding* b=nullptr,LVSId type=LVSId::Unset){slots.push_back({v,b,type,false});return slots.size()-1;}
    Binding* lookup(const string& name){for(auto p=scope;p;p=p->parent()){auto i=p->data.find(name);if(i!=p->data.end())return &i->second;}return nullptr;}
    bool resolve(const string& name,size_t& id){auto it=names.find(name);if(it!=names.end()){id=it->second;return true;}auto b=lookup(name);if(!b)return false;
        LVSId type=LVSId::Unset;if(b->type=="int")type=LVSId::SmallInt;else if(b->type=="bool")type=LVSId::Bool;else if(b->type=="string"||b->type=="str")type=LVSId::String;else if(b->type=="void"||b->type=="VOID")type=LVSId::Void;else if(b->type=="any")wanted=true;else return false;
        Value16 v;if(!unbox(b->v,v)||(type!=LVSId::Unset&&v.type!=type))return false;id=add(v,b,type);names.emplace(name,id);return true;}
    bool sequence(const string& name,size_t& id){if(names.count(name))return false;auto it=collections.find(name);if(it!=collections.end()){id=it->second;return true;}auto b=lookup(name);if(!b||b->v->type_id!=LVSId::List||dynamic_cast<LVSTypedList*>(b->v.get()))return false;
        for(size_t i=0;i<sequences.size();++i)if(sequences[i].owner==b->v){id=i;collections.emplace(name,id);return true;}
        Sequence seq;seq.owner=b->v;auto& a=b->v->a();if(a.size()>100000)return false;seq.values.reserve(a.size());seq.dirty.resize(a.size());LVSId first=LVSId::Unset;
        for(auto& item:a){Value16 v;if(!unbox(item,v))return false;if(first!=LVSId::Unset&&first!=v.type)wanted=true;first=v.type;seq.values.push_back(v);}id=sequences.size();sequences.push_back(std::move(seq));collections.emplace(name,id);return true;}
    bool expression(R n,size_t& id){if(!n)return false;auto k=n->k();
        if(k=="name")return resolve(n->t,id);
        if(k=="num"&&n->t.find_first_not_of("0123456789")==string::npos&&!n->t.empty()){auto v=parseint(n->t);if(v>INT64_MAX)return false;id=add(Value16::integer_value(v.convert_to<int64_t>()));return true;}
        if(k=="literal"&&(n->t=="TRUE"||n->t=="FALSE"||n->t=="VOID")){id=add(n->t=="VOID"?Value16():Value16::boolean(n->t=="TRUE"));return true;}
        if(k=="format"||k=="str"){string s;if(k=="str")s=n->t;else for(auto& a:n->a()){if(a->k()!="str")return false;s+=a->t;}id=add(Value16::string_value(intern(std::move(s))));return true;}
        if(k=="index"&&n->a().size()==2&&n->a()[0]->k()=="name"){size_t c,x;if(!sequence(n->a()[0]->t,c)||!expression(n->a()[1],x))return false;id=add();code.push_back({Op::Get,id,c,x});return true;}
        if(k=="call"&&n->a().size()==1){auto f=n->a()[0];if(f->k()!="attr"||f->t!="len"||f->a().size()!=1)return false;size_t x;if(!expression(f->a()[0],x))return false;id=add();code.push_back({Op::Len,id,x});return true;}
        if(k!="bin"||n->a().size()!=2)return false;Op op;
        if(n->t=="+")op=Op::Add;else if(n->t=="-")op=Op::Sub;else if(n->t=="*")op=Op::Mul;else if(n->t=="%")op=Op::Mod;else if(n->t=="/%")op=Op::FloorDiv;else if(n->t=="<")op=Op::Less;else if(n->t=="<=")op=Op::LessEq;else if(n->t==">")op=Op::Greater;else if(n->t==">=")op=Op::GreaterEq;else if(n->t=="==")op=Op::Eq;else if(n->t=="!=")op=Op::Ne;else return false;
        size_t a,b;if(!expression(n->a()[0],a)||!expression(n->a()[1],b))return false;id=add();code.push_back({op,id,a,b});return true;}
    bool statement(R n){if(n->k()=="pass")return true;
        if(n->k()=="if"){vector<size_t> ends;for(size_t j=0;j<n->a().size();j+=2){auto cond=n->a()[j];size_t branch=0;if(cond){size_t x;if(!expression(cond,x))return false;branch=code.size();code.push_back({Op::Branch,0,x});}for(auto& st:n->a()[j+1]->a())if(!statement(st))return false;if(cond){ends.push_back(code.size());code.push_back({Op::Jump});code[branch].d=code.size();}}for(auto j:ends)code[j].d=code.size();return true;}
        if(n->k()!="assign"||n->a().size()!=2)return false;size_t src;if(!expression(n->a()[1],src))return false;auto lhs=n->a()[0];
        if(lhs->k()=="index"&&n->t=="="&&lhs->a().size()==2&&lhs->a()[0]->k()=="name"){size_t c,x;if(!sequence(lhs->a()[0]->t,c)||!expression(lhs->a()[1],x))return false;code.push_back({Op::Set,c,x,src});return true;}
        if(lhs->k()!="name")return false;size_t dst;if(!resolve(lhs->t,dst)||(slots[dst].binding&&slots[dst].binding->constant))return false;
        Op op;if(n->t=="=")op=Op::Move;else if(n->t=="+=")op=Op::Add;else if(n->t=="-=")op=Op::Sub;else if(n->t=="*=")op=Op::Mul;else return false;code.push_back({op,dst,op==Op::Move?src:dst,src});return true;}
    bool compile(R n){if(clvs_external_native||!n||n->k()!="for")return false;for(auto p=scope;p;p=p->parent())if(p->resolver)return false;
        auto d=n->a()[0];if(d->names!=vector<string>{"int"}||d->a().size()!=1||lookup(d->t))return false;size_t init;if(!expression(d->a()[0],init))return false;size_t counter=add({},nullptr,LVSId::SmallInt);names.emplace(d->t,counter);code.push_back({Op::Move,counter,init});size_t top=code.size(),x;if(!expression(n->a()[1],x))return false;size_t branch=code.size();code.push_back({Op::Branch,0,x});for(auto& st:n->a()[3]->a())if(!statement(st))return false;if(!statement(n->a()[2]))return false;code.push_back({Op::Jump,top});code[branch].d=code.size();code.push_back({Op::Halt});return wanted&&code.size()<=512;}
    bool store(size_t dst,Value16 v){auto& slot=slots[dst];if(slot.constraint!=LVSId::Unset&&slot.constraint!=v.type)return false;slot.value=v;slot.dirty=true;return true;}
    bool index(size_t c,const Value16& x,size_t& pos){if(x.type!=LVSId::SmallInt)return false;int64_t i=x.integer,n=static_cast<int64_t>(sequences[c].values.size());if(i<0)i+=n;if(i<0||i>=n)return false;pos=static_cast<size_t>(i);return true;}
    template<bool Controlled>
    bool execute_impl(){
#if defined(__GNUC__) || defined(__clang__)
        size_t pc=0,steps=0;while(pc<code.size()&&++steps<=10000000){if constexpr(Controlled)task_control::tick();const auto& i=code[pc++];size_t pos;
            switch(i.op){
            case Op::Halt:return true;
            case Op::Jump:pc=i.d;break;
            case Op::Branch:if(!slots[i.a].value.truth())pc=i.d;break;
            case Op::Move:if(!store(i.d,slots[i.a].value))return false;break;
            case Op::Get:if(!index(i.a,slots[i.b].value,pos)||!store(i.d,sequences[i.a].values[pos]))return false;break;
            case Op::Set:if(!index(i.d,slots[i.a].value,pos))return false;sequences[i.d].values[pos]=slots[i.b].value;sequences[i.d].dirty[pos]=1;break;
            case Op::Len:{auto v=slots[i.a].value;if(v.type!=LVSId::String||!store(i.d,Value16::integer_value(v.str->second)))return false;break;}
            default:{auto a=slots[i.a].value,b=slots[i.b].value;int64_t r=0;Value16 result;
                if(i.op==Op::Eq||i.op==Op::Ne){bool eq=a.type==b.type&&(a.type==LVSId::String?a.str==b.str:a.integer==b.integer);result=Value16::boolean(eq==(i.op==Op::Eq));}
                else {if(a.type!=LVSId::SmallInt||b.type!=LVSId::SmallInt)return false;auto x=a.integer,y=b.integer;
                    switch(i.op){case Op::Add:if(__builtin_add_overflow(x,y,&r))return false;break;case Op::Sub:if(__builtin_sub_overflow(x,y,&r))return false;break;case Op::Mul:if(__builtin_mul_overflow(x,y,&r))return false;break;
                    case Op::Mod:case Op::FloorDiv:{if(!y||(x==INT64_MIN&&y==-1))return false;auto q=x/y,m=x%y;if(m!=0&&((m<0)!=(y<0))){--q;m+=y;}r=i.op==Op::Mod?m:q;break;}
                    case Op::Less:r=x<y;break;case Op::LessEq:r=x<=y;break;case Op::Greater:r=x>y;break;case Op::GreaterEq:r=x>=y;break;default:return false;}
                    result=(i.op==Op::Less||i.op==Op::LessEq||i.op==Op::Greater||i.op==Op::GreaterEq)?Value16::boolean(r):Value16::integer_value(r);}
                if(!store(i.d,result))return false;break;}
            }
        }
#endif
        return false;
    }
    bool execute(){return task_control::current?execute_impl<true>():execute_impl<false>();}
    void commit(){// Box all results before changing any public binding.
        vector<pair<V*,V>> writes;
        for(auto& slot:slots)if(slot.binding&&slot.dirty)writes.push_back({&slot.binding->v,box(slot.value)});
        for(auto& seq:sequences){auto& a=seq.owner->a();for(size_t j=0;j<seq.values.size();++j)if(seq.dirty[j])writes.push_back({&a[j],box(seq.values[j])});}
        for(auto& w:writes)*w.first=std::move(w.second);
    }
};
inline bool try_loop(R n,S s){Plan p(s);if(!p.compile(n)||!p.execute())return false;p.commit();return true;}
}
