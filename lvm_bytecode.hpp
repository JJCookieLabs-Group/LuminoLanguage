#pragma once
// GenVM instruction compiler. Only this compiler and the typed loop
// compiler consume syntax nodes. The executor consumes Code and Instruction.
#include <boost/container/small_vector.hpp>
namespace lvm {
// Generic bytecode stays dynamically typed. Decode the *operator*, not
// the operand type, once at compilation time.
enum class ScalarOp:uint8_t {Other,Add,Sub,Mul,Div,Mod,FloorDiv,BitAnd,BitOr,BitXor,Eq,Ne,Lt,Le,Gt,Ge,LShift,RShift};
inline ScalarOp scalar_op(const string& o){
    using B=ScalarOp;
    if(o=="+")return B::Add;if(o=="-")return B::Sub;if(o=="*")return B::Mul;
    if(o=="/")return B::Div;if(o=="%")return B::Mod;if(o=="/%")return B::FloorDiv;
    if(o=="BAND")return B::BitAnd;if(o=="BOR")return B::BitOr;if(o=="XOR")return B::BitXor;
    if(o=="LSHIFT")return B::LShift;if(o=="RSHIFT")return B::RShift;
    if(o=="==")return B::Eq;if(o=="!=")return B::Ne;if(o=="<")return B::Lt;
    if(o=="<=")return B::Le;if(o==">")return B::Gt;if(o==">=")return B::Ge;
    return B::Other;
}
// Most generic expressions are only a few values deep. Spill to the heap
// automatically for bigger expressions, without changing instruction order.
using OperandStack=boost::container::small_vector<V,8>;
enum class Op : uint8_t {
    Const,Load,Unary,Binary,Truth,Jump,JumpFalse,JumpTrue,Pop,
    Format,List,Tuple,Dict,GetAttr,GetIndex,Slice,Call,Select,Closure,
    Store,SetIndex,SetAttr,Multi,Declare,Import,Define,Enum,
    IfBlock,While,For,Each,Special,Signal,Switch,Try,WebBlock,CallNamed,CompoundName,CallNamedDirect,LoadLocal,CompoundAttrName,Nop,ArgPack,Set,LoadMembers,ImportDefault
};
struct Code; using P=shared_ptr<Code>;
struct Function;
struct Argument {
    P code,callback_name,callback_args,callback_receiver;
    string name,variable;vector<string> types;
    bool named=false,void_literal=false,callback_reference=false;
};
struct CallSite {
    enum Kind {Direct,Member,Named,SelectValue,SelectCall} kind=Direct;
    string name,receiver_name;P receiver;
    vector<Argument> args;
    bool direct_attr=false; // legacy exact quoted member lookup
};
// Shared by all nested programs produced by one compiler. A slot identifies
// a spelling, not a particular lexical binding. The executor resolves it
// lazily against the current scope.
inline constexpr size_t no_slot=static_cast<size_t>(-1);
struct NameTable {
    map<string,size_t> ids;
    size_t intern(const string& name){return ids.emplace(name,ids.size()).first->second;}
};
struct Instruction {
    Op op;ScalarOp scalar=ScalarOp::Other;string t,u;size_t count=0,target=0,slot=no_slot;int line=0;
    V constant;vector<string> names,sources;vector<P> blocks;
    shared_ptr<Function> fn;shared_ptr<CallSite> site;
    lumino_vm::R typed_recipe; // Detached compiler input, never executed.
    explicit Instruction(Op o,string t_=""):op(o),scalar(o==Op::Binary?scalar_op(t_):ScalarOp::Other),t(std::move(t_)){}
};
struct Code {vector<Instruction> ins;shared_ptr<NameTable> symbols;mutable int8_t reusable=-1,linear=-1,flow_shape=-1;};
struct Param {string name;vector<string> types;P fallback;};
inline bool lazy_mode=false;
struct Function {N deferred;string name,module,ret="any";bool cls=false,fast_captures=false,fast_inline_return=false;vector<Param> params;P body,fast_body,virtual_body;vector<string> fast_types;shared_ptr<lumino_vm::InlineFunction> inline_int;shared_ptr<const lce::Code> compact_call;shared_ptr<const lvm_local::Code> local_code;};
inline P program(){auto p=make_shared<Code>();adaptive_counts::add(adaptive_counts::code_blocks);return p;}
inline Instruction& emit(P p,Op op,string t=""){
    p->ins.emplace_back(op,std::move(t));auto& i=p->ins.back();
    if(p->symbols&&(op==Op::Load||op==Op::Store||op==Op::CompoundName))i.slot=p->symbols->intern(i.t);
    return i;
}
inline const char* opname(Op x){
    static const char* names[]={"CONST","LOAD","UNARY","BINARY","TRUTH","JUMP","JUMP_FALSE","JUMP_TRUE","POP","FORMAT","LIST","TUPLE","DICT","GET_ATTR","GET_INDEX","SLICE","CALL","SELECT","CLOSURE","STORE","SET_INDEX","SET_ATTR","MULTI","DECLARE","IMPORT","DEFINE","ENUM","IF_BLOCK","WHILE","FOR","EACH","SPECIAL","SIGNAL","SWITCH","TRY","WEB_BLOCK","CALL_NAMED","COMPOUND_NAME","CALL_NAMED_DIRECT","LOAD_LOCAL","COMPOUND_ATTR_NAME","NOP","ARG_PACK","SET","LOAD_MEMBERS","IMPORT_DEFAULT"};
    return names[static_cast<unsigned>(x)];
}
#if defined(LUMINO_COMPACT_BUILD) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("Os")
#endif
struct Compiler {
    shared_ptr<NameTable> symbols=make_shared<NameTable>();
    P program(){auto p=lvm::program();p->symbols=symbols;return p;}
    P expression(N n){auto p=program();expr(n,p);return p;}
    P statement(N n){auto p=program();stmt(n,p);return p;}
    P block(N n){auto p=program();for(auto& x:n->a())stmt(x,p);return p;}
    P setter(N n){auto p=program();if(n->k()=="name")emit(p,Op::Store,n->t);
        else if(n->k()=="index"){expr(n->a()[0],p);expr(n->a()[1],p);emit(p,Op::SetIndex);}
        else if(n->k()=="attr"){expr(n->a()[0],p);emit(p,Op::SetAttr,n->t);}
        else throw Error("invalid assignment target");return p;}
    void append(P dst,const P& src){
        size_t off=dst->ins.size();for(auto i:src->ins){
            if(i.op==Op::Jump||i.op==Op::JumpFalse||i.op==Op::JumpTrue)i.target+=off;
            dst->ins.push_back(std::move(i));
        }
    }
    Argument arg(N q){
        Argument a;a.named=q->k()=="named";auto e=a.named?q->a()[0]:q;
        if(a.named){a.name=q->t;a.types=q->names;}
        a.code=expression(e);if(e->k()=="name")a.variable=e->t;
        a.void_literal=e->k()=="literal"&&e->t=="VOID";
        a.callback_reference=e->k()=="name"||e->k()=="attr"||e->k()=="lambda";
        if(e->k()=="call"&&e->a().size()==3){
            auto f=e->a()[0];
            if(f->k()=="name"&&f->t=="function"){
                a.callback_name=expression(e->a()[1]);a.callback_args=expression(e->a()[2]);
            }else if(f->k()=="attr"&&f->t=="method"){
                a.callback_name=expression(e->a()[1]);a.callback_args=expression(e->a()[2]);a.callback_receiver=expression(f->a()[0]);
            }
        }
        return a;
    }
    shared_ptr<CallSite> callsite(N n){
        auto c=make_shared<CallSite>();auto f=n->a()[0];
        if(f->k()=="name"&&f->t=="function"){c->kind=CallSite::Named;}
        else if(f->k()=="attr"||f->k()=="qattr"){c->direct_attr=f->k()=="qattr";c->kind=CallSite::Member;c->name=f->t;c->receiver=expression(f->a()[0]);if(f->a()[0]->k()=="name")c->receiver_name=f->a()[0]->t;}
        else{c->kind=CallSite::Direct;c->receiver=expression(f);}
        for(size_t i=1;i<n->a().size();i++)c->args.push_back(arg(n->a()[i]));
        return c;
    }
    // LVCS can flatten scope-free conditionals into ordinary bytecode.
    // Functions requiring structured unwinding, local declarations, closures
    // or native callbacks deliberately retain the regular executor.
    P virtual_flatten(const P& source,bool& has_call){
        if(!source)return nullptr;
        auto out=program();vector<size_t> positions(source->ins.size()+1),jumps;
        for(size_t j=0;j<source->ins.size();++j){
            positions[j]=out->ins.size();const auto& i=source->ins[j];
            if(i.op==Op::IfBlock){
                vector<size_t> ends;
                for(size_t k=0;k<i.blocks.size();k+=2){
                    auto body=virtual_flatten(i.blocks[k+1],has_call);if(!body)return nullptr;
                    if(i.blocks[k]){
                        auto condition=virtual_flatten(i.blocks[k],has_call);if(!condition)return nullptr;
                        append(out,condition);size_t no=out->ins.size();emit(out,Op::JumpFalse);
                        emit(out,Op::Pop);append(out,body);ends.push_back(out->ins.size());emit(out,Op::Jump);
                        out->ins[no].target=out->ins.size();emit(out,Op::Pop);
                    }else append(out,body);
                }
                for(auto end:ends)out->ins[end].target=out->ins.size();
                continue;
            }
            switch(i.op){
                case Op::CallNamed:case Op::CallNamedDirect:has_call=true;break;
                case Op::Const:case Op::Load:case Op::Unary:case Op::Binary:case Op::Truth:
                case Op::Pop:case Op::Format:case Op::List:case Op::Tuple:case Op::Dict:case Op::Set:
                case Op::GetIndex:case Op::ArgPack:case Op::Store:case Op::CompoundName:
                case Op::SetIndex:case Op::Special:case Op::Nop:break;
                case Op::Jump:case Op::JumpFalse:case Op::JumpTrue:jumps.push_back(out->ins.size());break;
                case Op::Signal:if(i.t!="return")return nullptr;break;
                default:return nullptr;
            }
            out->ins.push_back(i);
        }
        positions.back()=out->ins.size();
        for(auto j:jumps)out->ins[j].target=positions.at(out->ins[j].target);
        return out;
    }
    static bool has_virtual_call(const P& p){
        if(!p)return false;
        for(const auto& i:p->ins){
            if(i.op==Op::CallNamed||i.op==Op::CallNamedDirect)return true;
            if(i.op==Op::IfBlock)for(const auto& block:i.blocks)if(has_virtual_call(block))return true;
        }
        return false;
    }
    void virtual_function(const shared_ptr<Function>& f){
        if(f->cls||!has_virtual_call(f->body))return;
        for(auto& param:f->params)if(param.fallback||has(param.types,"tmp")||has(param.types,"global"))return;
        bool has_call=false;auto p=virtual_flatten(f->body,has_call);
        if(p&&has_call)f->virtual_body=std::move(p);
    }
    void fast_function(const shared_ptr<Function>& f){
        if(f->cls||f->params.size()>16||!f->body||f->body->ins.empty()||f->body->ins.size()>64)return;
        vector<string> names,types;for(auto& x:f->params){
            if(x.types.size()!=1||has({"const","tmp","global"},x.types[0])||has(names,x.name))return;
            names.push_back(x.name);types.push_back(x.types[0]);
        }
        // Scope-free conditionals can execute in the same compact local frame.
        // Keep explicit return instructions in a flattened conditional.
        bool conditional=false;
        for(const auto& i:f->body->ins)if(i.op==Op::IfBlock){conditional=true;break;}
        auto source=f->body;
        if(conditional){bool calls=false;source=virtual_flatten(source,calls);if(!source||calls||source->ins.size()>128)return;}
        else{const auto& last=source->ins.back();if(last.op!=Op::Signal||last.t!="return"||last.count!=1)return;}
        auto p=program();bool captures=false;
        size_t end=source->ins.size()-(conditional?0:1);
        p->ins.reserve(end);
        for(size_t j=0;j<end;j++){
            auto i=source->ins[j];
            if(i.op==Op::Load){
                auto it=find(names.begin(),names.end(),i.t);
                if(it==names.end())captures=true;
                else{i.op=Op::LoadLocal;i.count=static_cast<size_t>(it-names.begin());}
            }else if(i.op==Op::Signal){if(!conditional||i.t!="return"||i.count>1)return;}
            else if(i.op!=Op::Const&&i.op!=Op::Unary&&i.op!=Op::Binary&&i.op!=Op::Truth&&i.op!=Op::Jump&&i.op!=Op::JumpFalse&&i.op!=Op::JumpTrue&&i.op!=Op::Pop&&i.op!=Op::Nop&&i.op!=Op::Format)return;
            p->ins.push_back(std::move(i));
        }
        f->fast_inline_return=!p->ins.empty()&&all_of(p->ins.begin(),p->ins.end(),[](const Instruction& i){
            switch(i.op){case Op::Const:case Op::Load:case Op::LoadLocal:case Op::Binary:case Op::Unary:case Op::Format:case Op::Nop:return true;default:return false;}
        });
        f->fast_body=p;f->fast_types=std::move(types);f->fast_captures=captures;
    }
    bool pure_int(const N& n,const vector<string>& names){
        if(!n)return false;
        if(n->k()=="name")return true; // lexical integer captures are validated by the typed plan
        if(n->k()=="num")return !n->t.empty()&&n->t.find_first_not_of("0123456789")==string::npos;
        if(n->k()=="un"&&(n->t=="+"||n->t=="-")&&n->a().size()==1)
            return n->a()[0]->k()=="num"&&pure_int(n->a()[0],names);
        if(n->k()=="bin"&&has({"+","-","*","%","/%","BAND","BOR","XOR"},n->t)&&n->a().size()==2)
            return pure_int(n->a()[0],names)&&pure_int(n->a()[1],names);
        return false;
    }
    bool pure_condition(const N& n,const vector<string>& names){
        if(!n)return false;
        if(n->k()=="literal")return n->t=="TRUE"||n->t=="FALSE";
        if(n->k()!="bin"||n->a().size()!=2)return false;
        if(n->t=="AND"||n->t=="OR")return pure_condition(n->a()[0],names)&&pure_condition(n->a()[1],names);
        return has({"<","<=",">",">=","==","!="},n->t)&&pure_int(n->a()[0],names)&&pure_int(n->a()[1],names);
    }
    void inline_function(const shared_ptr<Function>& f,N n){
        if(f->cls||f->params.size()>16)return;
        auto body=n->a()[1];
        // A no-argument VOID method with exactly one integer field update.
        if(f->ret=="VOID"&&f->params.empty()&&body->a().size()==1){
            auto a=body->a()[0];
            if(a->k()=="assign"&&a->a().size()==2&&has({"=","+=","-=","*="},a->t)){
                auto lhs=a->a()[0];auto rhs=a->a()[1];
                bool literal=rhs->k()=="num"||(rhs->k()=="un"&&rhs->a().size()==1&&rhs->a()[0]->k()=="num");
                if(lhs->k()=="attr"&&lhs->a().size()==1&&lhs->a()[0]->k()=="name"&&lhs->a()[0]->t=="self"&&literal&&pure_int(rhs,{})){
                    auto result=make_shared<lumino_vm::InlineFunction>();result->direct_allowed=n->u.empty();result->effect_field=lhs->t;result->effect_operator=a->t;
                    result->expression=lumino_vm::recipe(rhs);f->inline_int=std::move(result);
                }
            }
            return;
        }
        if(f->ret!="int"||body->a().empty())return;
        auto& statements=body->a();size_t start=0;
        while(start<statements.size()&&statements[start]->k()=="decl"){
            if(start==8)return;
            ++start;
        }
        auto count=statements.size()-start;if(count==0||count>2)return;
        auto is_return=[](const N& r){return r&&r->k()=="jump"&&r->t=="return"&&r->a().size()==1;};
        N ret,condition,alternate;
        auto first=statements[start];
        if(count==1&&is_return(first))ret=first;
        else if(first->k()=="if"&&(first->a().size()==2||first->a().size()==4)){
            auto one=first->a()[1];if(one->a().size()!=1||!is_return(one->a()[0]))return;
            ret=one->a()[0];condition=first->a()[0];
            if(first->a().size()==4&&count==1&&!first->a()[2]){
                auto other=first->a()[3];if(other->a().size()!=1||!is_return(other->a()[0]))return;alternate=other->a()[0];
            }else if(first->a().size()==2&&count==2&&is_return(statements[start+1]))alternate=statements[start+1];
            else return;
        }else return;
        auto result=make_shared<lumino_vm::InlineFunction>();result->direct_allowed=n->u.empty();
        for(size_t j=0;j<f->params.size();++j){auto& x=f->params[j];if(x.types!=vector<string>{"int"}||has(result->params,x.name))return;
            auto a=n->a()[0]->a()[j];if(!a->a().empty()&&!pure_int(a->a()[0],result->params))return;
            result->defaults.push_back(a->a().empty()?nullptr:lumino_vm::recipe(a->a()[0]));result->params.push_back(x.name);}
        if(start){
            if(any_of(result->defaults.begin(),result->defaults.end(),[](const auto& d){return bool(d);}))return;
            auto names=result->params;
            function<bool(const N&)> safe=[&](const N& v){
                if(!v)return false;
                if(v->k()=="name")return has(names,v->t);
                if(v->k()=="bin"&&(v->t=="%"||v->t=="/%")){
                    auto divisor=v->a()[1];if(divisor->k()!="num"||divisor->t.empty()||
                       divisor->t.find_first_not_of("0123456789")!=string::npos||parseint(divisor->t)==0)return false;
                }
                for(auto& child:v->a())if(!safe(child))return false;
                return true;
            };
            for(size_t j=0;j<start;++j){
                auto d=statements[j];
                if(d->names!=vector<string>{"int"}||d->a().size()!=1||has(names,d->t)||
                   !pure_int(d->a()[0],names)||!safe(d->a()[0]))return;
                result->prefix.emplace_back(d->t,lumino_vm::recipe(d->a()[0]));names.push_back(d->t);
            }
            if(!safe(ret->a()[0])||(condition&&(!safe(condition)||!safe(alternate->a()[0]))))return;
        }
        if(!pure_int(ret->a()[0],result->params))return;
        result->expression=lumino_vm::recipe(ret->a()[0]);
        if(condition){if(!pure_condition(condition,result->params)||!pure_int(alternate->a()[0],result->params))return;
            result->condition=lumino_vm::recipe(condition);result->alternate=lumino_vm::recipe(alternate->a()[0]);}
        f->inline_int=std::move(result);
    }
    shared_ptr<Function> function_def(N n,bool force=false){
        auto f=make_shared<Function>();f->name=n->t;f->module=n->u;f->cls=n->k()=="class";
        const bool defer=lazy_mode&&!force&&!f->cls;
        if(!f->cls){f->ret=n->names.at(0);for(auto& a:n->a()[0]->a())f->params.push_back({a->t,a->names,defer||a->a().empty()?nullptr:expression(a->a()[0])});}
        if(defer){f->deferred=std::move(n);adaptive_counts::add(adaptive_counts::deferred_functions);return f;}
        f->body=block(n->a()[1]);fast_function(f);virtual_function(f);inline_function(f,n);f->compact_call=lce::Compiler().compile(n);if(!lumino_legacy_syntax()){if(!f->compact_call&&!f->fast_body&&!f->virtual_body)f->local_code=lvm_local::Compiler().compile(n);else if(f->inline_int){auto local=lvm_local::Compiler().compile(n,true);if(local&&local->scalar_leaf)f->local_code=std::move(local);}}return f;
    }
    shared_ptr<Function> lambda_def(N n,bool force=false){
        auto f=make_shared<Function>();f->name="<lambda>";
        for(auto& x:n->names)f->params.push_back({x,{"any"},nullptr});
        if(lazy_mode&&!force){f->deferred=std::move(n);adaptive_counts::add(adaptive_counts::deferred_functions);return f;}
        f->body=expression(n->a()[0]);emit(f->body,Op::Signal,"return").count=1;fast_function(f);return f;
    }
    bool direct_arg(const N& n){
        if(!n)return false;const auto& k=n->k();
        if(k=="num"||k=="str"||k=="literal"||k=="name")return true;
        if(k!="bin"&&k!="un"&&k!="format"&&k!="tuple"&&k!="lst"&&k!="dct"&&k!="set")return false;
        return all_of(n->a().begin(),n->a().end(),[&](const N& a){return direct_arg(a);});
    }
    void expr(N n,P p){
        if(!n){emit(p,Op::Const).constant=val();return;}
        const auto& k=n->k();const auto& t=n->t;const auto& a=n->a();
        if(k=="num"){emit(p,Op::Const).constant=t.find_first_of(".eE")==string::npos?integer(parseint(t)):num(parse_float(t));return;}
        if(k=="str"){emit(p,Op::Const).constant=text(t);return;}
        if(k=="literal"){emit(p,Op::Const).constant=t=="TRUE"?make_lumino_bool(true):t=="FALSE"?make_lumino_bool(false):val();return;}
        if(k=="name"){emit(p,Op::Load,t);return;}
        if(k=="format"&&all_of(a.begin(),a.end(),[](const N& x){return x->k()=="str";})){string r;for(auto& x:a)r+=x->t;emit(p,Op::Const).constant=text(std::move(r));return;}
        if(k=="argpack"){expr(a[0],p);emit(p,Op::ArgPack);return;}
        if(k=="format"||k=="lst"||k=="tuple"||k=="dct"||k=="set"){for(auto& x:a)expr(x,p);emit(p,k=="format"?Op::Format:k=="lst"?Op::List:k=="tuple"?Op::Tuple:k=="set"?Op::Set:Op::Dict).count=a.size();return;}
        if(k=="lambda"){
            emit(p,Op::Closure).fn=lambda_def(n);return;
        }
        if(k=="un"){expr(a[0],p);emit(p,Op::Unary,t);return;}
        if(k=="bin"){
            expr(a[0],p);
            if(t=="AND"||t=="OR"){
                emit(p,Op::Truth);size_t j=p->ins.size();emit(p,t=="AND"?Op::JumpFalse:Op::JumpTrue);
                emit(p,Op::Pop);expr(a[1],p);emit(p,Op::Truth);p->ins[j].target=p->ins.size();
            }else{expr(a[1],p);emit(p,Op::Binary,t);}return;
        }
        if(k=="attr"||k=="qattr"){expr(a[0],p);emit(p,Op::GetAttr,t).u=k=="qattr"?"quoted":"";return;}
        if(k=="index"){expr(a[0],p);expr(a[1],p);emit(p,Op::GetIndex);return;}
        if(k=="slice"){expr(a[0],p);expr(a[1],p);expr(a[2],p);auto& i=emit(p,Op::Slice);i.count=(a[1]?1:0)|(a[2]?2:0);return;}
        if(k=="call"){
            if(a[0]->k()=="name"&&a[0]->t=="function"&&a.size()==3&&a[1]->k()!="named"&&a[2]->k()!="named"){
                if(a[1]->k()=="format"&&a[2]->k()=="tuple"&&all_of(a[1]->a().begin(),a[1]->a().end(),[](const N& x){return x->k()=="str";})){
                    string name;for(auto& x:a[1]->a())name+=x->t;for(auto& x:a[2]->a())expr(x,p);emit(p,Op::CallNamedDirect,name).count=a[2]->a().size();return;
                }
                expr(a[1],p);expr(a[2],p);emit(p,Op::CallNamed);return;
            }
            if(!lumino_legacy_syntax()&&a[0]->k()=="name"&&a[0]->t!="scan"&&all_of(a.begin()+1,a.end(),[&](const N& x){return direct_arg(x);})){
                for(size_t j=1;j<a.size();++j)expr(a[j],p);
                auto& ins=emit(p,Op::CallNamedDirect,a[0]->t);ins.count=a.size()-1;ins.u="direct";return;
            }
            emit(p,Op::Call).site=callsite(n);return;
        }
        if(k=="module"){
            auto c=make_shared<CallSite>();c->receiver_name=t;auto e=a[0];
            if(e->k()=="name"){c->kind=CallSite::SelectValue;c->name=e->t;}
            else if(e->k()=="call"&&e->a()[0]->k()=="name"){c->kind=CallSite::SelectCall;c->name=e->a()[0]->t;for(size_t j=1;j<e->a().size();++j)c->args.push_back(arg(e->a()[j]));}
            else throw Error("invalid module expression");
            emit(p,Op::Select).site=c;return;
        }
        throw Error("unsupported LumVM expression "+k);
    }
    void stmt(N n,P p){
        auto k=n->k(),t=n->t;auto& a=n->a();size_t first=p->ins.size();
        if(k=="import"||k=="import_default"){emit(p,k=="import_default"?Op::ImportDefault:Op::Import,t).u=n->u;}
        else if(k=="load_members"){auto& i=emit(p,Op::LoadMembers,t);i.names=n->names;for(auto& x:a)i.sources.push_back(x->k()=="str"?string(1,char(31))+x->t:x->t);}
        else if(k=="decl"){if(a.empty())emit(p,Op::Const).constant=val("unset");else expr(a[0],p);auto& i=emit(p,Op::Declare,t);i.names=n->names;i.count=!a.empty();}
        else if(k=="assign"){
            expr(a[1],p);
            if(t!="="&&a[0]->k()=="name"){auto& i=emit(p,Op::CompoundName,a[0]->t);i.u=t.substr(0,1);i.scalar=scalar_op(i.u);}
            else if(t!="="&&a[0]->k()=="attr"&&a[0]->a().size()==1&&a[0]->a()[0]->k()=="name"){
                auto& i=emit(p,Op::CompoundAttrName,a[0]->a()[0]->t);i.u=t.substr(0,1);i.scalar=scalar_op(i.u);i.names={a[0]->t};
            }
            else if(t!="="){ // RHS must be evaluated before the original lvalue.
                auto& i=emit(p,Op::Multi,t.substr(0,1));i.count=1;i.blocks={expression(a[0]),setter(a[0])};
            }else append(p,setter(a[0]));
        }
        else if(k=="multi"){
            for(auto& x:a[1]->a())expr(x,p);auto& i=emit(p,Op::Multi);i.count=a[1]->a().size();for(auto& x:a[0]->a())i.blocks.push_back(setter(x));
        }
        else if(k=="expr"){expr(a[0],p);emit(p,Op::Pop);}
        else if(k=="pass"){emit(p,Op::Nop);}
        else if(k=="jump"){if(!a.empty())expr(a[0],p);auto& i=emit(p,Op::Signal,t);i.u=n->u;i.count=a.size();}
        else if(k=="if"){auto& i=emit(p,Op::IfBlock);for(size_t j=0;j<a.size();j+=2){i.blocks.push_back(a[j]?expression(a[j]):nullptr);i.blocks.push_back(block(a[j+1]));}}
        else if(k=="while"){auto& i=emit(p,Op::While);i.blocks={expression(a[0]),block(a[1])};i.typed_recipe=lumino_vm::recipe(n);}
        else if(k=="for"){auto& i=emit(p,Op::For);i.blocks={statement(a[0]),expression(a[1]),statement(a[2]),block(a[3])};i.typed_recipe=lumino_vm::recipe(n);}
        else if(k=="each"){auto& i=emit(p,Op::Each,a[0]->t);i.names=a[0]->names;i.blocks={expression(a[1]),block(a[2])};i.typed_recipe=lumino_vm::recipe(n);}
        else if(k=="special"){for(auto& x:a)expr(x,p);emit(p,Op::Special,t).count=a.size();}
        else if(k=="switch"){expr(a[0],p);auto& i=emit(p,Op::Switch);for(size_t j=1;j<a.size();j++){i.blocks.push_back(a[j]->k()=="default"?nullptr:expression(a[j]->a()[0]));i.blocks.push_back(block(a[j]->a().back()));}}
        else if(k=="def"||k=="class"){auto& i=emit(p,Op::Define,t);i.fn=function_def(n);if(k=="class"&&a[0])i.blocks.push_back(expression(a[0]));}
        else if(k=="enum"){emit(p,Op::Enum,t).names=n->names;}
        else if(k=="try"){auto& i=emit(p,Op::Try);i.blocks.push_back(block(a[0]));for(size_t j=1;j<a.size();j++){if(a[j]->k()=="finally"){i.blocks.push_back(block(a[j]->a()[0]));i.count=1;}else{i.names.push_back(a[j]->t);i.blocks.push_back(block(a[j]->a()[0]));}}}
        else if(k=="webblock"){expr(a[0],p);emit(p,Op::WebBlock).blocks={block(a[1])};}
        else throw Error("unsupported LumVM statement "+k);
        if(first<p->ins.size())p->ins[first].line=n->line;
    }
};
#if defined(LUMINO_COMPACT_BUILD) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif
// Empty per-iteration lexical scopes can be omitted only when there are
// no declarations, closures or nested structured operations capturing them.
inline bool scope_free(const P& p){
    if(!p)return true;
    for(auto& i:p->ins){
        switch(i.op){
        case Op::Declare:case Op::Import:case Op::ImportDefault:case Op::LoadMembers:case Op::Define:case Op::Enum:case Op::Closure:
        case Op::For:case Op::While:case Op::Each:case Op::Try:case Op::WebBlock:return false;
        default:break;
        }
        if(i.fn)return false;
        if(i.site){if(!scope_free(i.site->receiver))return false;for(auto& a:i.site->args)if(!scope_free(a.code)||!scope_free(a.callback_name)||!scope_free(a.callback_args))return false;}
        for(auto& b:i.blocks)if(!scope_free(b))return false;
    }
    return true;
}
// A foreach iteration binding can be reused only when no operation can
// expose its scope, create a closure, or declare another local. This
// explicit allowlist also makes newly added bytecode conservative by default.
inline bool foreach_scope_reusable(const P& p){
    if(!p)return true;
    if(p->reusable>=0)return p->reusable!=0;
    // Cache only at execution time, after compilation has finished.
    p->reusable=0;
    for(const auto& i:p->ins){
        switch(i.op){
        case Op::Const:case Op::Load:case Op::Unary:case Op::Binary:
        case Op::Truth:case Op::Jump:case Op::JumpFalse:case Op::JumpTrue:case Op::Pop:
        case Op::Store:case Op::CompoundName:case Op::GetIndex:case Op::SetIndex:
        case Op::Format:case Op::List:case Op::Tuple:case Op::Dict:case Op::Set:
        case Op::Signal:case Op::Special:case Op::IfBlock:case Op::Nop:break;
        default:return false;
        }
        if(i.fn||i.site)return false;
        for(const auto& b:i.blocks)if(!foreach_scope_reusable(b))return false;
    }
    p->reusable=1;return true;
}
// Cache only a validated straight-line expression, optionally ending in
// one assignment. No AST matching, speculative execution or reordering.
inline bool linear_scalar(const P& p){
    if(p->linear>=0)return p->linear!=0;
    p->linear=0;
    if(p->ins.size()<5||p->ins.size()>128)return false;
    size_t depth=0,binaries=0,formats=0;
    for(size_t j=0;j<p->ins.size();++j){
        const auto& i=p->ins[j];
        switch(i.op){
        case Op::Load:case Op::Const:case Op::LoadLocal:++depth;break;
        case Op::Binary:
            if(depth<2||i.scalar==ScalarOp::Other)return false;
            --depth;++binaries;break;
        case Op::Format:
            if(i.count>depth)return false;
            depth=depth-i.count+1;++formats;break;
        case Op::Store:case Op::CompoundName:
            if(j+1!=p->ins.size()||depth!=1)return false;
            --depth;break;
        default:return false;
        }
    }
    if((binaries<2&&!formats)||depth>1)return false;
    p->linear=1;return true;
}
inline void disassemble(const P& p,ostream& out,int depth=0){
    if(!p)return;string pad(depth*2,' ');
    for(size_t j=0;j<p->ins.size();j++){
        const auto& i=p->ins[j];out<<pad<<j<<" "<<opname(i.op);
        if(!i.t.empty())out<<" "<<i.t;if(!i.u.empty())out<<" "<<i.u;
        if(i.op==Op::Jump||i.op==Op::JumpFalse||i.op==Op::JumpTrue)out<<" -> "<<i.target;
        if(i.constant)out<<" "<<show(i.constant);if(i.site&&!i.site->name.empty())out<<" "<<i.site->name;
        out<<"\n";
        if(i.fn){out<<pad<<"  function "<<i.fn->name<<"\n";if(i.fn->fast_body){out<<pad<<"  indexed fast body\n";disassemble(i.fn->fast_body,out,depth+1);}for(auto& a:i.fn->params)disassemble(a.fallback,out,depth+1);disassemble(i.fn->body,out,depth+1);}
        if(i.site){disassemble(i.site->receiver,out,depth+1);for(auto& a:i.site->args){disassemble(a.code,out,depth+1);if(a.callback_name){disassemble(a.callback_name,out,depth+1);disassemble(a.callback_args,out,depth+1);}}}
        for(auto& b:i.blocks)disassemble(b,out,depth+1);
    }
}
// Developer-only listing of canonical LumVM instructions, not a trace of a
// particular optimized runtime path. Preserve the legacy disassembly format.
struct BytecodeInspection {
    ostream& out;
    size_t instructions=0,blocks=0,functions=0,markers=0;
    std::array<size_t,static_cast<size_t>(Op::ImportDefault)+1> histogram{};
    static string quote(const string& s){
        string r="\"";
        static constexpr char hex[]="0123456789abcdef";
        for(unsigned char c:s){
            if(c=='"'||c=='\\'){r+='\\';r+=char(c);}
            else if(c=='\n')r+="\\n";else if(c=='\r')r+="\\r";else if(c=='\t')r+="\\t";
            else if(c<32||c==127){r+="\\x";r+=hex[c>>4];r+=hex[c&15];}
            else r+=char(c);
        }
        return r+'"';
    }
    void strings(const char* label,const vector<string>& values){
        if(values.empty())return;
        out<<" "<<label<<"=[";
        bool first=true;for(const auto& v:values){if(!first)out<<", ";first=false;out<<quote(v);}out<<"]";
    }
    void code(const P& p,const string& role,size_t depth=0){
        if(!p)return;
        const string pad(depth*2,' ');
        out<<pad<<"block "<<blocks++<<" "<<role<<" ("<<p->ins.size()<<" instructions)\n";
        for(size_t j=0;j<p->ins.size();++j){
            const auto& i=p->ins[j];
            ++instructions;++histogram[static_cast<size_t>(i.op)];if(i.line>0)++markers;
            out<<pad<<"  @"<<j<<" line="<<(i.line>0?to_string(i.line):"-")<<" "<<opname(i.op);
            if(!i.t.empty())out<<" t="<<quote(i.t);
            if(!i.u.empty())out<<" u="<<quote(i.u);
            switch(i.op){
                case Op::Jump:case Op::JumpFalse:case Op::JumpTrue:out<<" target=@"<<i.target;break;
                case Op::CallNamedDirect:case Op::List:case Op::Tuple:case Op::Set:case Op::Dict:
                case Op::Format:case Op::Slice:case Op::Multi:case Op::Declare:case Op::Special:
                case Op::Signal:case Op::Try:out<<" count="<<i.count;break;
                default:if(i.count)out<<" count="<<i.count;break;
            }
            if(i.constant)out<<" constant("<<i.constant->k()<<")="<<(i.constant->k()=="string"?quote(i.constant->sread()):quote(show(i.constant)));
            strings("names",i.names);strings("sources",i.sources);
            if(i.site){
                static constexpr const char* kinds[]={"direct","member","named","select-value","select-call"};
                out<<" call="<<kinds[static_cast<size_t>(i.site->kind)]
                   <<" receiver="<<quote(i.site->receiver_name)<<" member="<<quote(i.site->name)
                   <<" argc="<<i.site->args.size();
                if(i.site->direct_attr)out<<" quoted-member";
            }
            out<<"\n";
            if(i.fn){
                ++functions;
                out<<pad<<"    "<<(i.fn->cls?"class ":"function ")<<quote(i.fn->name);
                if(!i.fn->module.empty())out<<" module="<<quote(i.fn->module);
                out<<" returns="<<quote(i.fn->ret)<<"\n";
                for(const auto& a:i.fn->params){
                    out<<pad<<"    parameter "<<quote(a.name);strings("types",a.types);out<<"\n";
                    code(a.fallback,"default "+quote(a.name),depth+2);
                }
                code(i.fn->body,"body",depth+2);
            }
            if(i.site){
                code(i.site->receiver,"receiver",depth+2);
                for(size_t k=0;k<i.site->args.size();++k){
                    auto& a=i.site->args[k];auto arg="argument "+to_string(k);
                    if(a.named)arg+=" "+quote(a.name);
                    code(a.code,arg,depth+2);
                    code(a.callback_name,"callback name "+arg,depth+2);
                    code(a.callback_args,"callback args "+arg,depth+2);
                    code(a.callback_receiver,"callback receiver "+arg,depth+2);
                }
            }
            for(size_t k=0;k<i.blocks.size();++k)code(i.blocks[k],"child "+to_string(k),depth+2);
        }
    }
    void summary(){
        out<<"Summary: "<<instructions<<" instructions, "<<blocks<<" blocks, "<<functions
           <<" function/class declarations, "<<markers<<" recorded line markers\nOpcode counts:\n";
        for(size_t n=0;n<histogram.size();++n)if(histogram[n])out<<"  "<<opname(static_cast<Op>(n))<<": "<<histogram[n]<<"\n";
    }
};
inline void inspect_bytecode(const P& p,ostream& out){
    out<<"Canonical LumVM bytecode (instruction offsets are local to each block; '-' means no recorded line marker)\n";
    BytecodeInspection inspection{out};inspection.code(p,"root");inspection.summary();
}

}


