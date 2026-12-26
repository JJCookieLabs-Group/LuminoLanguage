// Generic counted search-loop superinstruction. A single conditional return
// is a common control-flow shape (search, scan, validation), independent of
// the workload's values or the name of the enclosing function.
struct GenericSearchOutcome {enum State:uint8_t{Done,Found,Bail};int64_t index;uint64_t completed;State state;};
// A general nonnegative remainder-predicate search admits a hot primitive
// kernel after sign/step/lexical guards. Execute every division and comparison.
template<bool Inclusive,bool Equal>
#if defined(__GNUC__) && !defined(__clang__)
__attribute__((optimize("O3")))
#endif
[[gnu::noinline]] static GenericSearchOutcome generic_remainder_search(int64_t x,int64_t bound,int64_t step,int64_t dividend,int64_t target){
    uint64_t completed=0;
    while(Inclusive?x<=bound:x<bound){
        if(((dividend%x)==target)==Equal)return {x,completed,GenericSearchOutcome::Found};
        if(x>INT64_MAX-step)return {x,completed,GenericSearchOutcome::Bail};
        x+=step;++completed;
    }
    return {x,completed,GenericSearchOutcome::Done};
}
[[gnu::noinline,gnu::cold]] bool generic_search_loop(const lvm::Instruction& inst,const S& s){
    using O=lvm::Op;using B=lvm::ScalarOp;
    if(task_control::current||clvs_external_native||lumino_debug::active()||inst.op!=O::For)return false;
    const auto& cp=inst.blocks[1];const auto& up=inst.blocks[2];const auto& bp=inst.blocks[3];
    if(!cp||!up||!bp||cp->ins.size()!=3||up->ins.size()!=2||bp->ins.size()!=1)return false;
    const auto& c=cp->ins;const auto& u=up->ins;const auto& action=bp->ins[0];
    if(c[0].op!=O::Load||c[2].op!=O::Binary||c[2].scalar<B::Eq||c[2].scalar>B::Ge||
       u[1].op!=O::CompoundName||(u[1].scalar!=B::Add&&u[1].scalar!=B::Sub)||
       action.op!=O::IfBlock||action.blocks.size()!=2||!action.blocks[0]||!action.blocks[1])return false;
    const auto& pred=action.blocks[0]->ins;const auto& ret=action.blocks[1]->ins;
    if((pred.size()!=3&&pred.size()!=5)||pred.back().op!=O::Binary||pred.back().scalar<B::Eq||pred.back().scalar>B::Ge||
       (pred.size()==5&&(pred[2].op!=O::Binary||pred[2].scalar==B::Other||pred[2].scalar==B::Div||
                       (pred[2].scalar>=B::Eq&&pred[2].scalar<=B::Ge)))||
       (ret.size()!=1&&ret.size()!=2)||ret.back().op!=O::Signal||ret.back().t!="return"||
       ret.back().count!=ret.size()-1)return false;
    auto lookup=[&](const string& name)->Binding*{
        for(auto q=s;q;q=q->parent()){
            if(q->resolver)return nullptr;
            auto p=q->data.find(name);if(p!=q->data.end())return &p->second;
        }return nullptr;
    };
    auto small=[](Binding* p){return p&&p->v&&p->v->type_id==LVSId::SmallInt;};
    auto* index=lookup(u[1].t);
    if(!small(index)||index->constant||(index->type!="int"&&index->type!="any")||lookup(c[0].t)!=index)return false;
    struct Operand{int64_t value=0;bool current=false;};
    auto operand=[&](const lvm::Instruction& i,Operand& out){
        if(i.op==O::Const){if(!i.constant||i.constant->type_id!=LVSId::SmallInt)return false;out.value=i.constant->small_value();return true;}
        if(i.op!=O::Load)return false;
        auto* p=lookup(i.t);if(!small(p))return false;
        out={p->v->small_value(),p==index};return true;
    };
    Operand bound,step,left,right,compare;
    if(!operand(c[1],bound)||bound.current||!operand(u[0],step)||step.current||
       !operand(pred[0],left)||!operand(pred[1],right)||(pred.size()==5&&!operand(pred[3],compare)))return false;
    V literal;Binding* return_binding=nullptr;
    if(ret.size()==2){
        if(ret[0].op==O::Const)literal=ret[0].constant;
        else if(ret[0].op==O::Load){return_binding=lookup(ret[0].t);if(!return_binding||!return_binding->v||return_binding->v->type_id==LVSId::Unset)return false;}
        else return false;
    }
    int64_t x=index->v->small_value();bool changed=false;
    const bool calc=pred.size()==5;
    auto value=[&](const Operand& o){return o.current?x:o.value;};
    auto test=[](B op,int64_t a,int64_t b){
        switch(op){case B::Eq:return a==b;case B::Ne:return a!=b;case B::Lt:return a<b;case B::Le:return a<=b;case B::Gt:return a>b;case B::Ge:return a>=b;default:return false;}
    };
    auto flush=[&]{if(changed)store_register(u[1],*index,RegisterValue::integer(x));};
    gc_maybe();
    if(calc&&pred[2].scalar==B::Mod&&!left.current&&right.current&&!compare.current&&
       left.value>=0&&x>0&&step.value>0&&u[1].scalar==B::Add&&
       (c[2].scalar==B::Lt||c[2].scalar==B::Le)&&
       (pred.back().scalar==B::Eq||pred.back().scalar==B::Ne)){
        auto out=c[2].scalar==B::Le?
            (pred.back().scalar==B::Eq?generic_remainder_search<true,true>(x,bound.value,step.value,left.value,compare.value):generic_remainder_search<true,false>(x,bound.value,step.value,left.value,compare.value)):
            (pred.back().scalar==B::Eq?generic_remainder_search<false,true>(x,bound.value,step.value,left.value,compare.value):generic_remainder_search<false,false>(x,bound.value,step.value,left.value,compare.value));
        x=out.index;changed=out.completed!=0;
        lvm_instructions+=out.completed*(3+1+pred.size()+2);
        if(out.state==GenericSearchOutcome::Found){
            lvm_instructions+=3+1+pred.size()+ret.size();
            if(ret.front().line)line=ret.front().line;else if(ret.back().line)line=ret.back().line;
            flush();throw Jump{"return","",ret.size()==1?val():return_binding?return_binding->v:literal};
        }
        if(out.state==GenericSearchOutcome::Bail){flush();return false;}
        lvm_instructions+=3;if(c[2].line)line=c[2].line;
        flush();return true;
    }
    while(test(c[2].scalar,x,bound.value)){
        int64_t lhs=value(left),rhs=value(right);
        if(calc){
            int64_t result;if(!scalar_int(pred[2].scalar,lhs,rhs,result)){flush();return false;}
            lhs=result;rhs=value(compare);
        }
        if(test(pred.back().scalar,lhs,rhs)){
            lvm_instructions+=3+1+pred.size()+ret.size();
            if(ret.front().line)line=ret.front().line;else if(ret.back().line)line=ret.back().line;
            flush();
            throw Jump{"return","",ret.size()==1?val():return_binding?return_binding->v:literal};
        }
        int64_t next;if(!scalar_int(u[1].scalar,x,step.value,next)){flush();return false;}
        x=next;changed=true;lvm_instructions+=3+1+pred.size()+2;
    }
    lvm_instructions+=3;if(c[2].line)line=c[2].line;
    flush();return true;
}
