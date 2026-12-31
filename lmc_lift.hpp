// Canonical bytecode -> compiler input, only for recognized structures.
// No source parser, no independent executable recipe in the file.
struct LiftUnsupported{};
struct Lifter {
    unsigned level=0;
    struct Guard{unsigned& n;Guard(unsigned& x):n(x){if(++n>64){--n;throw LiftUnsupported{};}}~Guard(){--n;}};
    [[noreturn]] static void no(){throw LiftUnsupported{};}
    static N mk(string k,string t="",vector<N> a={}){return node(std::move(k),std::move(t),std::move(a));}
    static N constant(const V& v){
        switch(v->type_id){
        case LVSId::Void:return mk("literal","VOID");
        case LVSId::Unset:return mk("lmc_unset");
        case LVSId::Bool:return mk("literal",v->b()?"TRUE":"FALSE");
        case LVSId::SmallInt:return mk("num",to_string(v->small_value()));
        case LVSId::BigInt:return mk("num",asint(v).str());
        case LVSId::Float:if(!isfinite(v->d()))no();return mk("num",float_text(v->d()));
        case LVSId::String:return mk("str",v->sread());
        default:no();
        }
    }
    N expression(const P& p){if(!p)no();return expression(p,0,p->ins.size());}
    N expression(const P& p,size_t from,size_t to){
        Guard g(level);auto r=read(p,from,to);if(!r.first.empty()||r.second.size()!=1)no();return r.second.back();
    }
    N block(const P& p){
        Guard g(level);if(!p)no();auto r=read(p,0,p->ins.size());if(!r.second.empty())no();return mk("block","",std::move(r.first));
    }
    N statement(const P& p){auto b=block(p);if(b->a().size()!=1)no();return b->a()[0];}
    N function(const shared_ptr<Function>& f,const vector<P>& parents={}){
        Guard g(level);if(!f)no();auto n=mk(f->cls?"class":"def",f->name);n->u=f->module;
        if(f->cls){n->a().push_back(parents.empty()?nullptr:expression(parents.at(0)));}
        else{auto params=mk("params");for(auto& x:f->params){auto p=mk("param",x.name);p->names=x.types;if(x.fallback)p->a().push_back(expression(x.fallback));params->a().push_back(p);}
            n->names={f->ret};n->a().push_back(params);}
        n->a().push_back(block(f->body));return n;
    }
    N loop(const Instruction& i){
        Guard g(level);switch(i.op){
        case Op::While:return mk("while","",{expression(i.blocks[0]),block(i.blocks[1])});
        case Op::For:return mk("for","",{statement(i.blocks[0]),expression(i.blocks[1]),statement(i.blocks[2]),block(i.blocks[3])});
        case Op::Each:{auto d=mk("decl",i.t);d->names=i.names;return mk("each","",{d,expression(i.blocks[0]),block(i.blocks[1])});}
        default:no();
        }
    }
    vector<N> args(const CallSite& c){vector<N> a;for(auto& x:c.args){auto e=expression(x.code);if(x.named){auto q=mk("named",x.name,{e});q->names=x.types;e=q;}a.push_back(e);}return a;}
    N callsite(const CallSite& c){
        auto a=args(c);
        if(c.kind==CallSite::SelectValue){if(!a.empty())no();return mk("module",c.receiver_name,{mk("name",c.name)});}
        if(c.kind==CallSite::SelectCall){a.insert(a.begin(),mk("name",c.name));return mk("module",c.receiver_name,{mk("call","",std::move(a))});}
        N f;if(c.kind==CallSite::Direct)f=expression(c.receiver);
        else if(c.kind==CallSite::Member)f=mk(c.direct_attr?"qattr":"attr",c.name,{expression(c.receiver)});
        else if(c.kind==CallSite::Named)f=mk("name","function");else no();
        a.insert(a.begin(),f);return mk("call","",std::move(a));
    }
    pair<vector<N>,vector<N>> read(const P& p,size_t start,size_t end){
        if(!p||end>p->ins.size()||start>end||end-start>512)no();
        vector<N> done,stack;int line=0;
        auto pop=[&](){if(stack.empty())no();auto n=stack.back();stack.pop_back();return n;};
        auto take=[&](size_t k){if(k>stack.size())no();vector<N> a(stack.end()-k,stack.end());stack.resize(stack.size()-k);return a;};
        auto stmt=[&](N n){if(!stack.empty())no();n->line=line;line=0;done.push_back(std::move(n));};
        using O=Op;
        for(size_t pc=start;pc<end;++pc){
            auto& i=p->ins[pc];if(!line&&i.line)line=i.line;
            switch(i.op){
            case O::Const:stack.push_back(constant(i.constant));break;
            case O::Load:stack.push_back(mk("name",i.t));break;
            case O::Unary:{auto a=pop();stack.push_back(mk("un",i.t,{a}));break;}
            case O::Binary:{auto b=pop(),a=pop();stack.push_back(mk("bin",i.t,{a,b}));break;}
            case O::Truth:{
                if(pc+3>=end)no();auto& j=p->ins[pc+1];if((j.op!=O::JumpTrue&&j.op!=O::JumpFalse)||p->ins[pc+2].op!=O::Pop||j.target<=pc+3||j.target>end||p->ins[j.target-1].op!=O::Truth)no();
                auto a=pop(),b=expression(p,pc+3,j.target-1);stack.push_back(mk("bin",j.op==O::JumpFalse?"AND":"OR",{a,b}));pc=j.target-1;break;
            }
            case O::Format:case O::List:case O::Tuple:case O::Dict:case O::Set:stack.push_back(mk(i.op==O::Format?"format":i.op==O::List?"lst":i.op==O::Tuple?"tuple":i.op==O::Dict?"dct":"set","",take(i.count)));break;
            case O::GetAttr:{auto a=pop();stack.push_back(mk(i.u=="quoted"?"qattr":"attr",i.t,{a}));break;}
            case O::GetIndex:{auto b=pop(),a=pop();stack.push_back(mk("index","",{a,b}));break;}
            case O::Slice:{auto e=pop(),b=pop(),a=pop();stack.push_back(mk("slice","",{a,(i.count&1)?b:nullptr,(i.count&2)?e:nullptr}));break;}
            case O::ArgPack:{auto a=pop();stack.push_back(mk("argpack","",{a}));break;}
            case O::Call:case O::Select:stack.push_back(callsite(*i.site));break;
            case O::CallNamedDirect:{auto a=take(i.count);if(i.u=="direct"){a.insert(a.begin(),mk("name",i.t));}
                else if(i.u.empty()){a={mk("name","function"),mk("format","",{mk("str",i.t)}),mk("tuple","",std::move(a))};}else no();
                stack.push_back(mk("call","",std::move(a)));break;}
            case O::CallNamed:{auto a=take(2);a.insert(a.begin(),mk("name","function"));stack.push_back(mk("call","",std::move(a)));break;}
            case O::Pop:{auto a=pop();stmt(mk("expr","",{a}));break;}
            case O::Declare:{auto a=pop();auto d=mk("decl",i.t);d->names=i.names;if(i.count)d->a().push_back(a);else if(a->k()!="lmc_unset")no();stmt(d);break;}
            case O::Store:case O::CompoundName:{auto a=pop();stmt(mk("assign",i.op==O::Store?"=":i.u+"=",{mk("name",i.t),a}));break;}
            case O::CompoundAttrName:{auto a=pop();stmt(mk("assign",i.u+"=",{mk("attr",i.names[0],{mk("name",i.t)}),a}));break;}
            case O::SetIndex:{auto idx=pop(),obj=pop(),rhs=pop();stmt(mk("assign","=",{mk("index","",{obj,idx}),rhs}));break;}
            case O::SetAttr:{auto obj=pop(),rhs=pop();stmt(mk("assign","=",{mk("attr",i.t,{obj}),rhs}));break;}
            case O::Import:case O::ImportDefault:{auto n=mk(i.op==O::ImportDefault?"import_default":"import",i.t);n->u=i.u;stmt(n);break;}
            case O::Enum:{auto n=mk("enum",i.t);n->names=i.names;stmt(n);break;}
            case O::Define:stmt(function(i.fn,i.blocks));break;
            case O::IfBlock:{vector<N> a;for(size_t j=0;j<i.blocks.size();j+=2){a.push_back(i.blocks[j]?expression(i.blocks[j]):nullptr);a.push_back(block(i.blocks[j+1]));}stmt(mk("if","",std::move(a)));break;}
            case O::While:case O::For:case O::Each:stmt(loop(i));break;
            case O::Signal:{auto n=mk("jump",i.t,take(i.count));n->u=i.u;stmt(n);break;}
            case O::Special:stmt(mk("special",i.t,take(i.count)));break;
            case O::Nop:stmt(mk("pass"));break;
            default:no(); // unknown/unstructured bytecode stays Generic
            }
        }
        // Prevent arbitrary bytecode from making a malformed unset expression.
        for(auto& n:stack)if(n->k()=="lmc_unset")no();
        return {std::move(done),std::move(stack)};
    }
};
// Exact generic semantic equivalence, ignoring only source line, name slots
// and computed execution plans. The checked roundtrip is never executed.
inline bool equivalent(const P& a,const P& b);
inline bool same_constant(const V& a,const V& b){
    if(!a||!b)return !a&&!b;if(a->type_id!=b->type_id)return false;
    switch(a->type_id){case LVSId::Void:case LVSId::Unset:return true;
    case LVSId::SmallInt:return a->small_value()==b->small_value();
    case LVSId::BigInt:return asint(a)==asint(b);
    case LVSId::Float:return std::bit_cast<uint64_t>(a->d())==std::bit_cast<uint64_t>(b->d());
    case LVSId::String:return a->sread()==b->sread();case LVSId::Bool:return a->b()==b->b();default:return false;}
}
inline bool same_function(const shared_ptr<Function>& a,const shared_ptr<Function>& b){
    if(!a||!b)return !a&&!b;
    if(a->name!=b->name||a->module!=b->module||a->ret!=b->ret||a->cls!=b->cls||a->params.size()!=b->params.size())return false;
    for(size_t j=0;j<a->params.size();++j){auto& x=a->params[j];auto& y=b->params[j];if(x.name!=y.name||x.types!=y.types||!equivalent(x.fallback,y.fallback))return false;}
    return equivalent(a->body,b->body);
}
inline bool same_site(const shared_ptr<CallSite>& a,const shared_ptr<CallSite>& b){
    if(!a||!b)return !a&&!b;
    if(a->kind!=b->kind||a->name!=b->name||a->receiver_name!=b->receiver_name||a->direct_attr!=b->direct_attr||a->args.size()!=b->args.size()||!equivalent(a->receiver,b->receiver))return false;
    for(size_t j=0;j<a->args.size();++j){auto& x=a->args[j];auto& y=b->args[j];if(x.name!=y.name||x.variable!=y.variable||x.types!=y.types||x.named!=y.named||x.void_literal!=y.void_literal||x.callback_reference!=y.callback_reference||!equivalent(x.code,y.code)||!equivalent(x.callback_name,y.callback_name)||!equivalent(x.callback_args,y.callback_args)||!equivalent(x.callback_receiver,y.callback_receiver))return false;}
    return true;
}
inline bool same_instruction(const Instruction& x,const Instruction& y){
    if(x.op!=y.op||x.scalar!=y.scalar||x.t!=y.t||x.u!=y.u||x.count!=y.count||x.target!=y.target||x.names!=y.names||x.sources!=y.sources||!same_constant(x.constant,y.constant)||x.blocks.size()!=y.blocks.size()||!same_function(x.fn,y.fn)||!same_site(x.site,y.site))return false;
    for(size_t j=0;j<x.blocks.size();++j)if(!equivalent(x.blocks[j],y.blocks[j]))return false;return true;
}
inline bool equivalent(const P& a,const P& b){
    if(!a||!b)return !a&&!b;if(a->ins.size()!=b->ins.size())return false;
    for(size_t j=0;j<a->ins.size();++j)if(!same_instruction(a->ins[j],b->ins[j]))return false;return true;
}
inline void check_tree(const N& n){
    vector<pair<N,unsigned>> todo{{n,0}};size_t items=0;
    while(!todo.empty()){auto [x,d]=std::move(todo.back());todo.pop_back();if(!x)continue;if(d>128||++items>4096||x->k()=="lmc_unset")throw LiftUnsupported{};for(auto& a:x->a())todo.emplace_back(a,d+1);}
}
inline void restore_typed(Instruction& i){
    try{
        if(i.op==Op::While||i.op==Op::For||i.op==Op::Each){
            auto n=Lifter().loop(i);n->line=i.line;check_tree(n);auto check=Compiler().statement(n);
            if(check->ins.size()==1&&same_instruction(i,check->ins.front()))i.typed_recipe=std::move(check->ins.front().typed_recipe);
        }else if(i.op==Op::Define&&i.fn&&!i.fn->cls){
            auto n=Lifter().function(i.fn);check_tree(n);auto f=Compiler().function_def(n);
            if(same_function(i.fn,f)){i.fn->inline_int=std::move(f->inline_int);i.fn->compact_call=std::move(f->compact_call);i.fn->local_code=std::move(f->local_code);}
        }
    }catch(const LiftUnsupported&){}catch(const Error&){} // Ineligible: never sacrifice generic execution.
}
