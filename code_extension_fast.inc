// Fast counted loops calling a genuine initialized codeExtension view.
// Only a local integer counter, a single result assignment, and simple
// argument expressions are accepted. No source-specific names or outputs
// are assumed. The generic engine retains its logical instruction accounting.
bool try_extension_call_loop(const lvm::Instruction& inst,const S& s){
    using O=lvm::Op;using B=lvm::ScalarOp;using E=code_extension::Op;
    if(inst.blocks.size()!=4||!inst.blocks[0]||!inst.blocks[1]||!inst.blocks[2]||!inst.blocks[3])return false;
    const auto& init=inst.blocks[0]->ins;const auto& test=inst.blocks[1]->ins;
    const auto& update=inst.blocks[2]->ins;const auto& body=inst.blocks[3]->ins;
    if(init.size()!=2||init[1].op!=O::Declare||init[1].names!=vector<string>{"int"}||
       test.size()!=3||test[0].op!=O::Load||test[0].t!=init[1].t||test[2].op!=O::Binary||
       update.size()!=2||update[0].op!=O::Const||update[1].op!=O::CompoundName||update[1].t!=init[1].t||
       body.size()!=2||body[0].op!=O::Call||!body[0].site||body[1].op!=O::Store)return false;
    const auto& site=*body[0].site;const auto& iterator=init[1].t;const auto& destination=body[1].t;
    if(site.kind!=lvm::CallSite::Member||site.direct_attr||!site.receiver||site.receiver->ins.size()!=1||
       site.receiver->ins[0].op!=O::Load||iterator==destination)return false;
    const auto& receiver=site.receiver->ins[0].t;
    if(receiver==iterator||receiver==destination)return false;
    auto op=code_extension::lookup(site.name);bool package=site.name=="method";
    if(!package&&op==E::Other)return false;
    auto binding=[&](const string& n)->Binding*{
        for(auto q=s;q;q=q->parent()){
            if(q->resolver)return nullptr;
            auto p=q->data.find(n);if(p!=q->data.end())return &p->second;
        }return nullptr;
    };
    auto scalar=[&](const lvm::Instruction& i,int64_t& result){
        V v;if(i.op==O::Const)v=i.constant;else if(i.op==O::Load){auto b=binding(i.t);if(!b)return false;v=b->v;}else return false;
        if(!v||v->type_id!=LVSId::SmallInt)return false;result=v->small_value();return true;
    };
    auto cond=test[2].scalar;
    if(cond!=B::Lt&&cond!=B::Le&&cond!=B::Gt&&cond!=B::Ge)return false;
    if(test[1].op==O::Load&&(test[1].t==destination||test[1].t==iterator))return false;
    int64_t index,limit,step;
    if(!scalar(init[0],index)||!scalar(test[1],limit)||!scalar(update[0],step))return false;
    if(update[1].u=="-"){if(step==INT64_MIN)return false;step=-step;}
    else if(update[1].u!="+")return false;
    bool ascending=cond==B::Lt||cond==B::Le,inclusive=cond==B::Le||cond==B::Ge;
    if((ascending&&step<=0)||(!ascending&&step>=0)||
       (ascending&&limit>INT64_MAX-step)||(!ascending&&limit<INT64_MIN-step))return false;
    auto more=[&]{return ascending?(inclusive?index<=limit:index<limit):(inclusive?index>=limit:index>limit);};
    if(!more())return false;
    auto dst=binding(destination),module=binding(receiver);
    if(!dst||dst->constant||!module||!pkg_is(module->v)||!module->v->ready())return false;
    // The destination may be reassigned, but not a receiver or loop bound.
    // Restrict result contracts to ordinary, side-effect-free scalar/list types.
    if(!has({"int","any","bool","float","string","str","lst"},dst->type))return false;
    enum class Arg:uint8_t{Fixed,Counter,Destination};
    A args;vector<Arg> kinds;
    auto add_arg=[&](const lvm::Instruction& i){
        V v;Arg kind=Arg::Fixed;
        if(i.op==O::Const)v=i.constant;
        else if(i.op==O::Load){
            if(i.t==iterator){kind=Arg::Counter;v=integer_small(index);}
            else if(i.t==destination){kind=Arg::Destination;v=dst->v;}
            else{auto b=binding(i.t);if(!b)return false;v=b->v;}
        }else return false;
        if(!v||v->type_id==LVSId::Unset)return false;
        args.push_back(std::move(v));kinds.push_back(kind);return true;
    };
    V f;bool compact=false,fast=false;size_t arg_instructions=0;
    for(const auto& a:site.args)if(a.named||!a.code)return false;
    if(package){
        if(site.args.size()!=2)return false;
        const auto& name=site.args[0].code->ins;const auto& tuple=site.args[1].code->ins;
        if(name.size()!=1||name[0].op!=O::Const||!name[0].constant||name[0].constant->type_id!=LVSId::String||
           tuple.empty()||tuple.back().op!=O::Tuple||tuple.back().count!=tuple.size()-1||tuple.size()>17)return false;
        const string& method=name[0].constant->sread();
        auto ext=module->v;auto target=ext->scope()->parent();
        if(method.empty()||(pkg_public(ext)&&method[0]=='_')||!target||target->resolver)return false;
        auto found=target->data.find(pkg_key(method));if(found==target->data.end()||found->second.v->type_id!=LVSId::Function)return false;
        f=found->second.v;const auto& def=f->bytecode();
        if(def->params.size()!=tuple.size()-1)return false;
        // Only pure compact integer or pure register-return functions.
        // General package functions can mutate scope, throw or call arbitrary
        // code, and therefore retain ordinary per-invocation dispatch.
        compact=vm_enabled&&def->compact_call&&!def->compact_call->recursive;
        fast=can_register_call(f,tuple.size()-1)&&!def->fast_captures&&def->fast_inline_return;
        if(!compact&&!fast)return false;
        for(size_t j=0;j+1<tuple.size();++j)if(!add_arg(tuple[j]))return false;
        arg_instructions=name.size()+tuple.size();
    }else{
        if(site.args.size()!=code_extension::arity(op))return false;
        // A genuine module member must still exist. Read-only builtins are
        // bound by the same code_extension::invoke implementation.
        auto member=module->v->scope()->data.find(site.name);
        if(member==module->v->scope()->data.end()||member->second.v->type_id!=LVSId::Native||!member->second.constant)return false;
        for(const auto& a:site.args){if(a.code->ins.size()!=1||!add_arg(a.code->ins[0]))return false;++arg_instructions;}
    }
    // Preserve the outer native-call depth plus the package invocation depth.
    if(call_depth>=(package?511:512))return false;
    if(!vm_enabled)lvm_instructions+=init.size()+test.size();
    const auto per_iteration=body.size()+site.receiver->ins.size()+arg_instructions+update.size()+test.size();
    try{while(more()){
        gc_maybe();
        for(size_t j=0;j<args.size();++j){
            if(kinds[j]==Arg::Counter){
                if(args[j].use_count()==1&&args[j]->type_id==LVSId::SmallInt)static_cast<LVSSmallInt&>(*args[j]).value_=index;
                else args[j]=integer_small(index);
            }else if(kinds[j]==Arg::Destination)args[j]=dst->v;
        }
        // No userspace function is invoked by context queries. Re-evaluate
        // each call (including cwd and fresh lists) instead of memoizing results.
        if(!package){
            DepthGuard guard(call_depth,512,"Recursion limit exceeded");
            if(op==E::Argc)store_register(body[1],*dst,RegisterValue::integer(static_cast<int64_t>(code_extension::process.args.size())));
            else if(op==E::IsCompiled)store_register(body[1],*dst,RegisterValue::boolean(code_extension::process.mode=="bytecode"||code_extension::process.mode=="native"));
            else dst->v=check(code_extension::invoke(op,std::span<const V>(args.data(),args.size())),dst->type);
        }else{
            DepthGuard outer(call_depth,512,"Recursion limit exceeded");
            int64_t result;
            if(compact&&lce::execute(*f->bytecode()->compact_call,args,result)){
                ++lvm_fast_calls;store_register(body[1],*dst,RegisterValue::integer(result));
            }else if(fast){
                DepthGuard inner(call_depth,512,"Recursion limit exceeded");
                auto value=register_call_inline_result(f,args.data(),args.size());
                store_register(body[1],*dst,std::move(value));
            }else dst->v=check(call(f,args),dst->type);
        }
        if(!vm_enabled)lvm_instructions+=per_iteration;
        index+=step;
    }}catch(const LocatedError&){throw;}catch(const Error& e){throw LocatedError(e.what(),body[0].line?body[0].line:inst.line);}
    return true;
}
