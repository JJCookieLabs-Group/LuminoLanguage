// Generic adaptive instance accessors/mutators. Guard the actual method and
// actual receiver/self binding every time. Never cache an instance's field
// address or replace dynamic dispatch with a method of a different instance.
[[gnu::noinline,gnu::cold]] bool try_generic_class_method(const V& obj,const lvm::CallSite& site,const S& caller,V& result){
    const auto& name=site.name;
    using O=lvm::Op;using B=lvm::ScalarOp;
    if(task_control::current||clvs_external_native||lumino_debug::active()||!obj->scope()||obj->scope()->resolver)return false;
    auto scope=obj->scope();auto found=scope->data.find(name);
    if(found==scope->data.end()||!found->second.v||found->second.v->type_id!=LVSId::Function)return false;
    const auto& f=found->second.v;const auto& def=f->bytecode();
    if(!def||def->cls||!def->module.empty()||def->params.size()!=site.args.size()||site.args.size()>1||def->virtual_body||!def->body)return false;
    if(vm_enabled&&(def->local_code||def->compact_call||def->fast_body))return false;
    V self;
    for(auto q=f->scope();q;q=q->parent()){
        if(q->resolver)return false;
        auto it=q->data.find("self");if(it!=q->data.end()){self=it->second.v;break;}
    }
    if(self!=obj)return false;
    const auto& code=def->body->ins;
    if(site.args.size()==1){
        const auto& param=def->params[0];const auto& argument=site.args[0];
        auto type=dtype(param.types);
        if(param.name=="self"||param.fallback||(type!="int"&&type!="any")||argument.named||!argument.code||
           argument.code->ins.size()!=1||(def->ret!="VOID"&&def->ret!="void"&&def->ret!="any"))return false;
        bool compound=code.size()==2&&code[0].op==O::Load&&code[0].t==param.name&&
            code[1].op==O::CompoundAttrName&&code[1].t=="self"&&code[1].names.size()==1&&
            (code[1].scalar==B::Add||code[1].scalar==B::Sub||code[1].scalar==B::Mul);
        bool assignment=code.size()==3&&code[0].op==O::Load&&code[0].t==param.name&&
            code[1].op==O::Load&&code[1].t=="self"&&code[2].op==O::SetAttr;
        if(!compound&&!assignment)return false;
        const auto& field_name=compound?code[1].names[0]:code[2].t;
        auto field=scope->data.find(field_name);
        if(field==scope->data.end()||field->second.constant||!field->second.v||
           (field->second.type!="int"&&field->second.type!="any")||
           (compound&&field->second.v->type_id!=LVSId::SmallInt))return false;
        // A simple positional operand can be peeked without evaluating a
        // callback or invoking a lazy resolver. No effectful argument is
        // evaluated before a possible bailout.
        const auto& arg_ins=argument.code->ins[0];V arg;
        if(arg_ins.op==O::Const)arg=arg_ins.constant;
        else if(arg_ins.op==O::Load){
            for(auto q=caller;q;q=q->parent()){
                if(q->resolver)return false;
                auto it=q->data.find(arg_ins.t);if(it!=q->data.end()){arg=it->second.v;break;}
            }
        }
        if(!arg||arg->type_id!=LVSId::SmallInt)return false;
        gc_maybe();++lvm_instructions;if(arg_ins.line)line=arg_ins.line;
        task_control::poll();DepthGuard guard(call_depth,512,"Recursion limit exceeded");gc_maybe();
        int at=line;for(const auto& i:code)if(i.line)at=i.line;line=at;lvm_instructions+=code.size();
        try{
            if(compound)generic_compound(code[1],field->second,arg);
            else field->second.v=check(arg,field->second.type);
        }catch(const LocatedError&){throw;}catch(const Error& e){throw LocatedError(e.what(),at);}
        result=check(val(),def->ret);return true;
    }
    if(code.size()==2&&code[0].op==O::Const&&code[0].constant&&code[0].constant->type_id==LVSId::SmallInt&&
       code[1].op==O::CompoundAttrName&&code[1].t=="self"&&code[1].names.size()==1&&
       (code[1].scalar==B::Add||code[1].scalar==B::Sub||code[1].scalar==B::Mul)&&
       (def->ret=="VOID"||def->ret=="void"||def->ret=="any")){
        auto field=scope->data.find(code[1].names[0]);
        if(field==scope->data.end()||field->second.constant||!field->second.v||
           field->second.v->type_id!=LVSId::SmallInt||(field->second.type!="int"&&field->second.type!="any"))return false;
        task_control::poll();DepthGuard guard(call_depth,512,"Recursion limit exceeded");gc_maybe();
        int at=code[0].line?code[0].line:line;if(code[1].line)at=code[1].line;line=at;
        lvm_instructions+=2;
        try{generic_compound(code[1],field->second,code[0].constant);}
        catch(const LocatedError&){throw;}catch(const Error& e){throw LocatedError(e.what(),at);}
        result=check(val(),def->ret);return true;
    }
    if(code.size()==3&&code[0].op==O::Load&&code[0].t=="self"&&
       code[1].op==O::GetAttr&&code[1].u.empty()&&code[2].op==O::Signal&&code[2].t=="return"&&code[2].count==1){
        auto field=scope->data.find(code[1].t);
        if(field==scope->data.end()||!field->second.v||field->second.v->type_id==LVSId::Unset)return false;
        task_control::poll();DepthGuard guard(call_depth,512,"Recursion limit exceeded");gc_maybe();
        for(const auto& i:code)if(i.line)line=i.line;
        lvm_instructions+=3;result=check(field->second.v,def->ret);return true;
    }
    return false;
}
