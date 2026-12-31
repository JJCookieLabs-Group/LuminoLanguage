// Generic adaptive scalar flow. Lower private Generic bytecode into a compact,
// dynamically guarded plan. No typed recipes, no local/Optimized VM dispatch.
// Scalar registers and guarded packed integer lists are shadowed: on any
// failure the ordinary Generic loop resumes from its untouched entry state.
struct GenericFlow {
    using O=lvm::Op;using B=lvm::ScalarOp;
    enum class K:uint8_t{Any,Int,Bool,List};
    enum class F:uint8_t{Const,Load,Store,Compound,Binary,Neg,Not,BitNot,Plus,Truth,Pop,Jump,FalseKeep,TrueKeep,FalsePop,Nop,EnterLoop,BinaryPair,BinaryRhs,StoreOperand,CompoundOperand,TruthFalseKeep,TruthTrueKeep,TruthFalsePop,CheckResult,Fail,Return,ListGet,ListSet,ListLen,ListAppend,ListPop};
    struct Cell {int64_t n=0;bool boolean=false,valid=false,list=false;};
    struct Slot {Binding* external=nullptr;K type=K::Any;bool constant=false;Cell initial;};
    struct Operand {size_t slot=0;Cell immediate;bool load=false;};
    struct Ins {F op;B scalar=B::Other;size_t arg=0;Cell value;const lvm::Instruction* source=nullptr;uint8_t weight=1;Operand lhs,rhs;int line=0;};
    struct Loop {string kind;vector<size_t> breaks,continues;};
    S lexical;
    vector<Ins> code;vector<Slot> slots;vector<map<string,size_t>> names;
    vector<Loop> loops;map<string,size_t> external_names;
    bool bad=false,inlining=false,collection_ops=false;
    vector<size_t> inline_returns;
    K inline_result=K::Any;
    map<string,shared_ptr<lvm::Function>> call_targets;
    explicit GenericFlow(const S& scope):lexical(scope){names.emplace_back();}
    static bool kind(const string& type,K& out){if(type=="int")out=K::Int;else if(type=="bool")out=K::Bool;else if(type=="any")out=K::Any;else return false;return true;}
    static bool cell(const V& v,Cell& out){
        if(!v)return false;
        if(v->type_id==LVSId::SmallInt){out={v->small_value(),false,true};return true;}
        if(v->type_id==LVSId::Bool){out={int64_t(v->b()),true,true};return true;}
        return false;
    }
    static bool scalar(const Cell& c){return c.valid&&!c.list;}
    static bool accepts(K k,const Cell& c){return scalar(c)&&(k==K::Any||(k==K::Bool?c.boolean:k==K::Int&&!c.boolean));}
    static bool packed_binding(const Binding& b){
        return clvs_hash_enabled()&&b.v&&b.v->type_id==LVSId::List&&
               (b.type=="any"||b.type=="lst"||b.type=="lst:int"||b.type=="lst:any")&&clvs_native_list(b.v);
    }
    static bool packed_member(const lvm::CallSite& site){
        if(site.kind!=lvm::CallSite::Member||site.direct_attr||!site.receiver)return false;
        if(site.name=="len"||site.name=="pop")return site.args.empty();
        return site.name=="append"&&site.args.size()==1&&!site.args[0].named&&site.args[0].code;
    }
    size_t emit(F op,const lvm::Instruction* source=nullptr,bool logical=true){
        if(code.size()>=2048)bad=true;
        Ins i;i.op=op;i.source=source;i.weight=logical?1:0;i.line=source?source->line:0;code.push_back(i);return code.size()-1;
    }
    size_t lookup(const string& name){
        for(auto it=names.rbegin();it!=names.rend();++it){auto p=it->find(name);if(p!=it->end())return p->second;}
        if(inlining){bad=true;return 0;}
        auto known=external_names.find(name);if(known!=external_names.end())return known->second;
        for(auto q=lexical;q;q=q->parent()){
            if(q->resolver)break;
            auto p=q->data.find(name);if(p==q->data.end())continue;
            Slot slot;slot.external=&p->second;slot.constant=p->second.constant;
            if(packed_binding(p->second)){collection_ops=true;slot.type=K::List;slot.initial={0,false,true,true};}
            else if(!kind(p->second.type,slot.type)||!cell(p->second.v,slot.initial)||!accepts(slot.type,slot.initial))break;
            if(slots.size()>=128)break;
            size_t id=slots.size();slots.push_back(slot);external_names[name]=id;return id;
        }
        bad=true;return 0;
    }
    size_t declare_local(const lvm::Instruction& i){
        Slot slot;
        if(!i.count||has(i.names,"tmp")||has(i.names,"global")||has(i.names,"const")||!kind(dtype(i.names),slot.type)||names.back().count(i.t)||slots.size()>=128){bad=true;return 0;}
        auto id=slots.size();slots.push_back(slot);names.back()[i.t]=id;return id;
    }
    void block(const lvm::P& p){names.emplace_back();lower(p);names.pop_back();}
    void loop(const lvm::Instruction& i,bool outer){
        if(bad||loops.size()>=12){bad=true;return;}
        bool f=i.op==O::For;
        if(!outer)emit(F::EnterLoop,&i);
        if(f&&!outer){names.emplace_back();lower(i.blocks[0]);}
        size_t start=code.size();
        lower(i.blocks[f?1:0]);
        size_t done=emit(F::FalsePop,nullptr,false);
        loops.push_back({f?"for":"while",{},{}});
        block(i.blocks[f?3:1]);
        size_t cont=code.size();
        if(f)lower(i.blocks[2]);
        auto back=emit(F::Jump,nullptr,false);code[back].arg=start;
        size_t end=code.size();code[done].arg=end;
        for(auto p:loops.back().breaks)code[p].arg=end;
        for(auto p:loops.back().continues)code[p].arg=cont;
        loops.pop_back();
        if(f&&!outer)names.pop_back();
    }
    // Inline only ordinary, capture-free scalar bytecode into the private
    // Generic shadow frame. No Optimized/Typed recipe or machine code is used.
    // Any guard/type/overflow failure discards the shadow and replays unchanged.
    void inline_call(const lvm::Instruction& i){
        if(inlining||call_depth>=512){bad=true;return;}
        for(const auto& frame:names)if(frame.count(i.t)){bad=true;return;}
        V target;
        for(auto q=lexical;q;q=q->parent()){
            if(q->resolver){bad=true;return;}
            auto it=q->data.find(i.t);if(it!=q->data.end()){target=it->second.v;break;}
        }
        if(!target||target->type_id!=LVSId::Function){bad=true;return;}
        auto def=target->bytecode();
        if(!def||def->deferred||def->cls||!def->module.empty()||i.count!=def->params.size()||!kind(def->ret,inline_result)){bad=true;return;}
        auto saved=std::move(names);names.clear();names.emplace_back();inlining=true;
        inline_returns.clear();
        vector<size_t> params;
        for(const auto& param:def->params){
            Slot slot;
            if(param.fallback||has(param.types,"tmp")||has(param.types,"global")||has(param.types,"const")||
               !kind(dtype(param.types),slot.type)||names.back().count(param.name)||slots.size()>=128){bad=true;break;}
            const auto id=slots.size();slots.push_back(slot);names.back()[param.name]=id;params.push_back(id);
        }
        if(!bad){
            auto start=emit(F::Nop,&i);(void)start;
            for(auto it=params.rbegin();it!=params.rend();++it){auto z=emit(F::Store,&i,false);code[z].arg=*it;}
            lower(def->body);
            emit(F::Fail,nullptr,false); // missing/void return must use the ordinary path
            for(auto z:inline_returns)code[z].arg=code.size();
            if(inline_returns.empty())bad=true;
        }
        names=std::move(saved);inlining=false;inline_returns.clear();
        if(!bad)call_targets.emplace(i.t,std::move(def));
    }
    void lower(const lvm::P& p){
        if(!p||bad)return;
        if(p->ins.size()>2048){bad=true;return;}
        vector<size_t> positions(p->ins.size()+1);
        vector<pair<size_t,size_t>> jumps;
        for(size_t j=0;j<p->ins.size()&&!bad;++j){
            positions[j]=code.size();const auto& i=p->ins[j];
            switch(i.op){
            case O::Const:{auto z=emit(F::Const,&i);if(!cell(i.constant,code[z].value))bad=true;break;}
            case O::Load:{auto slot=lookup(i.t);auto z=emit(F::Load,&i);code[z].arg=slot;break;}
            case O::Declare:{auto slot=declare_local(i);auto z=emit(F::Store,&i);code[z].arg=slot;break;}
            case O::Store:case O::CompoundName:{
                auto slot=lookup(i.t);if(bad||slots[slot].constant||slots[slot].type==K::List){bad=true;break;}
                auto z=emit(i.op==O::Store?F::Store:F::Compound,&i);code[z].arg=slot;code[z].scalar=i.scalar;break;
            }
            case O::Binary:{auto z=emit(F::Binary,&i);code[z].scalar=i.scalar;break;}
            case O::Unary:{
                if(i.t=="+" )emit(F::Plus,&i);else if(i.t=="-")emit(F::Neg,&i);
                else if(i.t=="NOT"||i.t=="!")emit(F::Not,&i);else if(i.t=="BNOT")emit(F::BitNot,&i);
                else bad=true;break;
            }
            case O::Truth:emit(F::Truth,&i);break;
            case O::Pop:emit(F::Pop,&i);break;
            case O::Nop:emit(F::Nop,&i);break;
            case O::Jump:case O::JumpFalse:case O::JumpTrue:{
                auto z=emit(i.op==O::Jump?F::Jump:i.op==O::JumpFalse?F::FalseKeep:F::TrueKeep,&i);
                if(i.target>p->ins.size())bad=true;else jumps.push_back({z,i.target});break;
            }
            case O::IfBlock:{
                emit(F::Nop,&i);vector<size_t> ends;
                for(size_t k=0;k+1<i.blocks.size()&&!bad;k+=2){
                    if(i.blocks[k]){
                        lower(i.blocks[k]);auto no=emit(F::FalsePop,nullptr,false);
                        block(i.blocks[k+1]);ends.push_back(emit(F::Jump,nullptr,false));code[no].arg=code.size();
                    }else block(i.blocks[k+1]);
                }
                for(auto z:ends)code[z].arg=code.size();break;
            }
            case O::For:case O::While:if(inlining)bad=true;else loop(i,false);break;
            case O::GetIndex:case O::SetIndex:
                if(inlining)bad=true;else{collection_ops=true;emit(i.op==O::GetIndex?F::ListGet:F::ListSet,&i);}break;
            case O::Call:{
                if(inlining||!i.site||!packed_member(*i.site)){bad=true;break;}
                collection_ops=true;emit(F::Nop,&i);lower(i.site->receiver);
                for(const auto& arg:i.site->args)lower(arg.code);
                emit(i.site->name=="len"?F::ListLen:i.site->name=="pop"?F::ListPop:F::ListAppend,&i,false);
                break;
            }
            case O::CallNamedDirect:inline_call(i);break;
            case O::Signal:{
                if(i.t=="return"&&i.count<=1){
                    if(inlining){if(!i.count){bad=true;break;}auto z=emit(F::CheckResult,&i);code[z].arg=static_cast<size_t>(inline_result);inline_returns.push_back(emit(F::Jump,nullptr,false));}
                    else{auto z=emit(F::Return,&i);code[z].arg=i.count;}break;
                }
                if(inlining||i.count||(i.t!="break"&&i.t!="continue")){bad=true;break;}
                bool found=false;for(auto it=loops.rbegin();it!=loops.rend();++it)if(i.u.empty()||i.u==it->kind){
                    auto z=emit(F::Jump,&i);(i.t=="break"?it->breaks:it->continues).push_back(z);found=true;break;
                }if(!found)bad=true;break;
            }
            default:bad=true;break;
            }
        }
        if(bad)return;
        positions.back()=code.size();for(auto [z,target]:jumps)code[z].arg=positions[target];
    }
    static bool branch(F op){
        return op==F::Jump||op==F::FalseKeep||op==F::TrueKeep||op==F::FalsePop||
               op==F::TruthFalseKeep||op==F::TruthTrueKeep||op==F::TruthFalsePop;
    }
    static bool atom(F op){return op==F::Const||op==F::Load;}
    static Operand operand(const Ins& i){return {i.arg,i.value,i.op==F::Load};}
    // Fusion is CFG-safe: never consume an instruction that is a jump
    // target. Each fused micro-op carries its original logical weight.
    void compact(){
        if(bad||code.size()<3)return;
        vector<uint8_t> boundary(code.size()+1,0);vector<size_t> positions(code.size()+1);
        for(auto& i:code)if(branch(i.op)){if(i.arg>code.size()){bad=true;return;}boundary[i.arg]=1;}
        vector<Ins> out;out.reserve(code.size());
        for(size_t p=0;p<code.size();){
            positions[p]=out.size();Ins fused=code[p];size_t n=1;
            auto next=[&](size_t k){return p+k<code.size()&&!boundary[p+k];};
            if(atom(code[p].op)&&next(1)&&atom(code[p+1].op)&&next(2)&&code[p+2].op==F::Binary){
                fused=code[p+2];fused.op=F::BinaryPair;fused.lhs=operand(code[p]);fused.rhs=operand(code[p+1]);n=3;
            }else if(atom(code[p].op)&&next(1)&&code[p+1].op==F::Binary){
                fused=code[p+1];fused.op=F::BinaryRhs;fused.rhs=operand(code[p]);n=2;
            }else if(atom(code[p].op)&&next(1)&&(code[p+1].op==F::Store||code[p+1].op==F::Compound)){
                fused=code[p+1];fused.op=fused.op==F::Store?F::StoreOperand:F::CompoundOperand;fused.rhs=operand(code[p]);n=2;
            }else if(code[p].op==F::Truth&&next(1)){
                auto op=code[p+1].op;
                if(op==F::FalseKeep||op==F::TrueKeep||op==F::FalsePop){
                    fused=code[p+1];fused.op=op==F::FalseKeep?F::TruthFalseKeep:op==F::TrueKeep?F::TruthTrueKeep:F::TruthFalsePop;n=2;
                }
            }
            if(n>1){
                fused.weight=0;fused.line=0;
                for(size_t k=0;k<n;++k){positions[p+k]=out.size();fused.weight+=code[p+k].weight;if(code[p+k].line)fused.line=code[p+k].line;}
            }
            out.push_back(fused);p+=n;
        }
        positions.back()=out.size();for(auto& i:out)if(branch(i.op))i.arg=positions[i.arg];
        code=std::move(out);
    }
    void unbind(){
        lexical.reset();
        for(const auto& [name,index]:external_names){slots[index].external=nullptr;slots[index].initial={};}
    }
    bool rebind(const S& scope){
        // No cache retains a scope, box or binding across loop invocations.
        // Recheck the actual dynamic lexical binding and scalar contract.
        for(const auto& [name,def]:call_targets){
            V target;
            for(auto q=scope;q;q=q->parent()){
                if(q->resolver)break;
                auto it=q->data.find(name);if(it!=q->data.end()){target=it->second.v;break;}
            }
            if(!target||target->type_id!=LVSId::Function||target->bytecode()!=def){unbind();return false;}
        }
        for(const auto& [name,index]:external_names){
            Binding* found=nullptr;
            for(auto q=scope;q;q=q->parent()){
                if(q->resolver)break;
                auto it=q->data.find(name);if(it!=q->data.end()){found=&it->second;break;}
            }
            auto& slot=slots[index];K t;Cell value;
            if(!found||found->constant!=slot.constant){unbind();return false;}
            if(slot.type==K::List){
                if(!packed_binding(*found)){unbind();return false;}
                value={0,false,true,true};
            }else if(!kind(found->type,t)||t!=slot.type||!cell(found->v,value)||!accepts(t,value)){unbind();return false;}
            slot.external=found;slot.initial=value;
        }
        return true;
    }
    static bool binary(B op,const Cell& a,const Cell& b,Cell& result){
        if(!scalar(a)||!scalar(b))return false;
        if(op>=B::Eq&&op<=B::Ge){
            if(a.boolean!=b.boolean||(a.boolean&&op!=B::Eq&&op!=B::Ne))return false;
            result={op==B::Eq?a.n==b.n:op==B::Ne?a.n!=b.n:op==B::Lt?a.n<b.n:op==B::Le?a.n<=b.n:op==B::Gt?a.n>b.n:a.n>=b.n,true,true};return true;
        }
        if(a.boolean||b.boolean)return false;
        int64_t value;if(!scalar_int(op,a.n,b.n,value))return false;result={value,false,true};return true;
    }
    [[gnu::noinline]] bool execute_collections(Runtime& runtime){
        if(bad||slots.size()>128||code.size()>2048||(!call_targets.empty()&&call_depth>=512))return false;
        std::array<Cell,128> registers{},stack{};
        std::array<const lvm::Instruction*,128> written{};
        struct ShadowList{CLVSNativeIntListStorage* actual;CLVSIntBuffer values;bool changed=false;};
        vector<ShadowList> lists;size_t items=0;
        // Bound additional shadow storage; packed values detach only on mutation.
        constexpr size_t limit=1u<<20;
        size_t sp=0,pc=0;uint64_t instructions=0,nested_loops=0;int last_line=0;bool returned=false;Cell return_value;
        try{
        for(size_t j=0;j<slots.size();++j){
            registers[j]=slots[j].initial;if(slots[j].type!=K::List)continue;
            if(call_depth>=512||!slots[j].external||!packed_binding(*slots[j].external))return false;
            auto actual=clvs_native_list(slots[j].external->v);
            size_t id=0;for(;id<lists.size();++id)if(lists[id].actual==actual)break;
            if(id==lists.size()){
                auto n=actual->native_values.size();if(n>limit-items)return false;items+=n;
                lists.push_back({actual,actual->native_values,false});
            }
            registers[j].n=static_cast<int64_t>(id);
        }
        auto list=[&](Cell c)->ShadowList*{
            return c.valid&&c.list&&c.n>=0&&static_cast<uint64_t>(c.n)<lists.size()?&lists[static_cast<size_t>(c.n)]:nullptr;
        };
        auto index=[](const ShadowList& l,Cell k,size_t& pos){
            if(!scalar(k)||k.boolean)return false;
            auto n=l.values.size();if(k.n<0)k.n+=static_cast<int64_t>(n);
            if(k.n<0||static_cast<uint64_t>(k.n)>=n)return false;pos=static_cast<size_t>(k.n);return true;
        };
        while(pc<code.size()){
            const auto& i=code[pc++];instructions+=i.weight;
            if(i.line)last_line=i.line;
            auto read=[&](const Operand& o){return o.load?registers[o.slot]:o.immediate;};
            switch(i.op){
            case F::Const:if(sp==stack.size())return false;stack[sp++]=i.value;break;
            case F::Load:if(sp==stack.size()||!registers[i.arg].valid)return false;stack[sp++]=registers[i.arg];break;
            case F::Store:case F::Compound:{
                if(!sp)return false;auto rhs=stack[--sp];auto& dest=registers[i.arg];
                if(i.op==F::Compound){Cell out;if(!binary(i.scalar,dest,rhs,out))return false;rhs=out;}
                if(!accepts(slots[i.arg].type,rhs))return false;
                dest=rhs;written[i.arg]=i.source;break;
            }
            case F::Binary:{
                if(sp<2)return false;auto b=stack[--sp];auto a=stack[sp-1];Cell out;if(!binary(i.scalar,a,b,out))return false;
                stack[sp-1]=out;break;
            }
            case F::Neg:if(!sp||!scalar(stack[sp-1])||stack[sp-1].boolean||stack[sp-1].n==INT64_MIN)return false;stack[sp-1].n=-stack[sp-1].n;break;
            case F::BitNot:if(!sp||!scalar(stack[sp-1])||stack[sp-1].boolean)return false;stack[sp-1].n=~stack[sp-1].n;break;
            case F::Plus:if(!sp||!scalar(stack[sp-1]))return false;break;
            case F::Truth:case F::Not:if(!sp||!scalar(stack[sp-1]))return false;stack[sp-1]={i.op==F::Truth?stack[sp-1].n!=0:stack[sp-1].n==0,true,true};break;
            case F::Pop:if(!sp)return false;--sp;break;
            case F::Jump:pc=i.arg;break;
            case F::FalseKeep:case F::TrueKeep:if(!sp||!scalar(stack[sp-1]))return false;if((stack[sp-1].n!=0)==(i.op==F::TrueKeep))pc=i.arg;break;
            case F::FalsePop:if(!sp||!scalar(stack[sp-1]))return false;if(stack[--sp].n==0)pc=i.arg;break;
            case F::BinaryPair:{
                if(sp==stack.size())return false;Cell out;if(!binary(i.scalar,read(i.lhs),read(i.rhs),out))return false;
                stack[sp++]=out;break;
            }
            case F::BinaryRhs:{
                if(!sp)return false;Cell out;if(!binary(i.scalar,stack[sp-1],read(i.rhs),out))return false;
                stack[sp-1]=out;break;
            }
            case F::StoreOperand:case F::CompoundOperand:{
                auto rhs=read(i.rhs);auto& dest=registers[i.arg];
                if(i.op==F::CompoundOperand){Cell out;if(!binary(i.scalar,dest,rhs,out))return false;rhs=out;}
                if(!accepts(slots[i.arg].type,rhs))return false;dest=rhs;written[i.arg]=i.source;break;
            }
            case F::TruthFalseKeep:case F::TruthTrueKeep:if(!sp||!scalar(stack[sp-1]))return false;stack[sp-1]={stack[sp-1].n!=0,true,true};if((stack[sp-1].n!=0)==(i.op==F::TruthTrueKeep))pc=i.arg;break;
            case F::TruthFalsePop:if(!sp||!scalar(stack[sp-1]))return false;if(stack[--sp].n==0)pc=i.arg;break;
            case F::CheckResult:if(!sp||!accepts(static_cast<K>(i.arg),stack[sp-1]))return false;break;
            case F::Fail:return false;
            case F::Return:
                if(i.arg){if(!sp)return false;return_value=stack[--sp];if(!scalar(return_value))return false;}
                returned=true;pc=code.size();break;
            case F::ListGet:{
                if(sp<2)return false;auto k=stack[--sp];auto l=list(stack[sp-1]);size_t pos;
                if(!l||!index(*l,k,pos))return false;stack[sp-1]={l->values.get(pos),false,true};break;
            }
            case F::ListSet:{
                if(sp<3)return false;auto k=stack[--sp];auto l=list(stack[--sp]);auto v=stack[--sp];size_t pos;
                if(!l||!scalar(v)||v.boolean||!index(*l,k,pos))return false;
                l->values.set(pos,v.n);l->changed=true;break;
            }
            case F::ListLen:{
                if(!sp)return false;auto l=list(stack[sp-1]);if(!l)return false;
                stack[sp-1]={static_cast<int64_t>(l->values.size()),false,true};break;
            }
            case F::ListAppend:{
                if(sp<2||items==limit)return false;auto v=stack[--sp];auto l=list(stack[sp-1]);
                if(!l||!scalar(v)||v.boolean)return false;
                l->values.push_back(v.n);l->changed=true;++items;stack[sp-1]={};break;
            }
            case F::ListPop:{
                if(!sp)return false;auto l=list(stack[sp-1]);if(!l||l->values.empty())return false;
                stack[sp-1]={l->values.pop_back(),false,true};l->changed=true;--items;break;
            }
            case F::EnterLoop:++nested_loops;break;
            case F::Nop:break;
            }
        }
        }catch(const std::bad_alloc&){return false;}catch(const Error&){return false;}
        if(sp||pc!=code.size())return false;
        // No user callback or resource observer ran while shadow state was
        // live. Only now materialize written external scalar bindings.
        for(size_t j=0;j<slots.size();++j)if(slots[j].external&&written[j]){
            auto c=registers[j];
            runtime.store_register(*written[j],*slots[j].external,c.boolean?RegisterValue::boolean(c.n!=0):RegisterValue::integer(c.n));
        }
        for(auto& l:lists)if(l.changed)l.actual->native_values=std::move(l.values);
        runtime.lvm_instructions+=instructions;runtime.lvm_generic_loops+=nested_loops;
        if(last_line)runtime.line=last_line;
        if(returned)throw Jump{"return","",return_value.valid?(return_value.boolean?make_lumino_bool(return_value.n!=0):integer_small(return_value.n)):val()};
        return true;
    }
    // Pure scalar bytecode retains the original compact register layout
    // and dispatcher. Collection-aware plans use the shadow executor below;
    // a scalar instruction never pays for a list tag or alias operation.
    struct ScalarCell {int64_t n=0;bool boolean=false,valid=false;};
    static ScalarCell to_scalar(const Cell& c){return {c.n,c.boolean,c.valid};}
    static bool accepts_scalar(K k,const ScalarCell& c){return c.valid&&(k==K::Any||(k==K::Bool?c.boolean:!c.boolean));}
    static bool scalar_binary(B op,const ScalarCell& a,const ScalarCell& b,ScalarCell& result){
        if(!a.valid||!b.valid)return false;
        if(op>=B::Eq&&op<=B::Ge){
            if(a.boolean!=b.boolean||(a.boolean&&op!=B::Eq&&op!=B::Ne))return false;
            result={op==B::Eq?a.n==b.n:op==B::Ne?a.n!=b.n:op==B::Lt?a.n<b.n:op==B::Le?a.n<=b.n:op==B::Gt?a.n>b.n:a.n>=b.n,true,true};return true;
        }
        if(a.boolean||b.boolean)return false;
        int64_t value;if(!scalar_int(op,a.n,b.n,value))return false;result={value,false,true};return true;
    }
    [[gnu::noinline]] bool execute_scalar(Runtime& runtime){
        if(bad||slots.size()>128||code.size()>2048||(!call_targets.empty()&&call_depth>=512))return false;
        std::array<ScalarCell,128> registers{},stack{};
        std::array<const lvm::Instruction*,128> written{};
        for(size_t j=0;j<slots.size();++j)registers[j]=to_scalar(slots[j].initial);
        size_t sp=0,pc=0;uint64_t instructions=0,nested_loops=0;int last_line=0;bool returned=false;ScalarCell return_value;
        while(pc<code.size()){
            const auto& i=code[pc++];instructions+=i.weight;
            if(i.line)last_line=i.line;
            auto read=[&](const Operand& o){return o.load?registers[o.slot]:to_scalar(o.immediate);};
            switch(i.op){
            case F::Const:if(sp==stack.size())return false;stack[sp++]=to_scalar(i.value);break;
            case F::Load:if(sp==stack.size()||!registers[i.arg].valid)return false;stack[sp++]=registers[i.arg];break;
            case F::Store:case F::Compound:{
                if(!sp)return false;auto rhs=stack[--sp];auto& dest=registers[i.arg];
                if(i.op==F::Compound){ScalarCell out;if(!scalar_binary(i.scalar,dest,rhs,out))return false;rhs=out;}
                if(!accepts_scalar(slots[i.arg].type,rhs))return false;
                dest=rhs;written[i.arg]=i.source;break;
            }
            case F::Binary:{
                if(sp<2)return false;auto b=stack[--sp];auto a=stack[sp-1];ScalarCell out;if(!scalar_binary(i.scalar,a,b,out))return false;
                stack[sp-1]=out;break;
            }
            case F::Neg:if(!sp||stack[sp-1].boolean||stack[sp-1].n==INT64_MIN)return false;stack[sp-1].n=-stack[sp-1].n;break;
            case F::BitNot:if(!sp||stack[sp-1].boolean)return false;stack[sp-1].n=~stack[sp-1].n;break;
            case F::Plus:if(!sp)return false;break;
            case F::Truth:case F::Not:if(!sp)return false;stack[sp-1]={i.op==F::Truth?stack[sp-1].n!=0:stack[sp-1].n==0,true,true};break;
            case F::Pop:if(!sp)return false;--sp;break;
            case F::Jump:pc=i.arg;break;
            case F::FalseKeep:case F::TrueKeep:if(!sp)return false;if((stack[sp-1].n!=0)==(i.op==F::TrueKeep))pc=i.arg;break;
            case F::FalsePop:if(!sp)return false;if(stack[--sp].n==0)pc=i.arg;break;
            case F::BinaryPair:{
                if(sp==stack.size())return false;ScalarCell out;if(!scalar_binary(i.scalar,read(i.lhs),read(i.rhs),out))return false;
                stack[sp++]=out;break;
            }
            case F::BinaryRhs:{
                if(!sp)return false;ScalarCell out;if(!scalar_binary(i.scalar,stack[sp-1],read(i.rhs),out))return false;
                stack[sp-1]=out;break;
            }
            case F::StoreOperand:case F::CompoundOperand:{
                auto rhs=read(i.rhs);auto& dest=registers[i.arg];
                if(i.op==F::CompoundOperand){ScalarCell out;if(!scalar_binary(i.scalar,dest,rhs,out))return false;rhs=out;}
                if(!accepts_scalar(slots[i.arg].type,rhs))return false;dest=rhs;written[i.arg]=i.source;break;
            }
            case F::TruthFalseKeep:case F::TruthTrueKeep:if(!sp)return false;stack[sp-1]={stack[sp-1].n!=0,true,true};if((stack[sp-1].n!=0)==(i.op==F::TruthTrueKeep))pc=i.arg;break;
            case F::TruthFalsePop:if(!sp)return false;if(stack[--sp].n==0)pc=i.arg;break;
            case F::CheckResult:if(!sp||!accepts_scalar(static_cast<K>(i.arg),stack[sp-1]))return false;break;
            case F::Fail:return false;
            case F::Return:
                if(i.arg){if(!sp)return false;return_value=stack[--sp];if(!return_value.valid)return false;}
                returned=true;pc=code.size();break;
            case F::ListGet:case F::ListSet:case F::ListLen:case F::ListAppend:case F::ListPop:return false;
            case F::EnterLoop:++nested_loops;break;
            case F::Nop:break;
            }
        }
        if(sp||pc!=code.size())return false;
        // No user callback or resource observer ran while shadow state was
        // live. Only now materialize written external scalar bindings.
        for(size_t j=0;j<slots.size();++j)if(slots[j].external&&written[j]){
            auto c=registers[j];
            runtime.store_register(*written[j],*slots[j].external,c.boolean?RegisterValue::boolean(c.n!=0):RegisterValue::integer(c.n));
        }
        runtime.lvm_instructions+=instructions;runtime.lvm_generic_loops+=nested_loops;
        if(last_line)runtime.line=last_line;
        if(returned)throw Jump{"return","",return_value.valid?(return_value.boolean?make_lumino_bool(return_value.n!=0):integer_small(return_value.n)):val()};
        return true;
    }
    bool execute(Runtime& runtime){return collection_ops?execute_collections(runtime):execute_scalar(runtime);}

};
static bool generic_flow_shape(const lvm::P& p){
    using O=lvm::Op;using B=lvm::ScalarOp;
    if(!p)return true;if(p->flow_shape>=0)return p->flow_shape!=0;p->flow_shape=0;
    for(const auto& i:p->ins){
        switch(i.op){
        case O::Const:case O::Load:case O::Store:case O::Unary:case O::Truth:case O::Jump:case O::JumpFalse:
        case O::JumpTrue:case O::Pop:case O::Nop:case O::Declare:case O::IfBlock:case O::For:case O::While:case O::CallNamedDirect:
        case O::GetIndex:case O::SetIndex:break;
        case O::Call:
            if(!i.site||!GenericFlow::packed_member(*i.site)||!generic_flow_shape(i.site->receiver))return false;
            for(const auto& arg:i.site->args)if(!generic_flow_shape(arg.code))return false;
            break;
        case O::CompoundName:case O::Binary:if(i.scalar==B::Other||i.scalar==B::Div)return false;break;
        case O::Signal:if(i.t=="return"){if(i.count>1)return false;}else if(i.count||(i.t!="break"&&i.t!="continue"))return false;break;
        default:return false;
        }
        if(i.fn||(i.site&&i.op!=O::Call))return false;
        for(auto& child:i.blocks)if(!generic_flow_shape(child))return false;
    }p->flow_shape=1;return true;
}
struct CachedGenericFlow {lvm::P owner;unique_ptr<GenericFlow> plan;uint64_t used=0;};
map<const lvm::Instruction*,CachedGenericFlow> generic_flow_cache;
uint64_t generic_flow_clock=0;
[[gnu::noinline,gnu::cold]] bool generic_flow_loop(const lvm::P& owner,const lvm::Instruction& i,const S& s){
    if(task_control::current||clvs_external_native||lumino_debug::active())return false;
    bool f=i.op==lvm::Op::For;
    // Tiny bodies were already handled by the counted-loop superinstruction.
    const auto& body=i.blocks[f?3:1];
    if(body->ins.size()<=2&&!body->ins.empty()&&body->ins[0].op!=lvm::Op::IfBlock&&body->ins[0].op!=lvm::Op::For&&body->ins[0].op!=lvm::Op::While)return false;
    if(!generic_flow_shape(body)||!generic_flow_shape(i.blocks[f?1:0])||(f&&!generic_flow_shape(i.blocks[2])))return false;
    auto use=[&](GenericFlow& plan){
        // Clear all observed addresses on ordinary return, bailout and Jump.
        try{gc_maybe();bool ok=plan.execute(*this);plan.unbind();return ok;}
        catch(...){plan.unbind();throw;}
    };
    auto found=generic_flow_cache.find(&i);
    if(found!=generic_flow_cache.end()&&found->second.owner==owner){
        auto& cached=found->second;cached.used=++generic_flow_clock;
        if(cached.plan->rebind(s))return use(*cached.plan);
    }
    auto plan=make_unique<GenericFlow>(s);plan->loop(i,true);if(plan->bad)return false;plan->compact();if(plan->bad)return false;
    plan->lexical.reset();plan->names.clear();
    // Bound cache memory and lifetime. Large plans execute once.
    if(plan->code.size()<=256){
        if(generic_flow_cache.size()>=(adaptive_low_memory_enabled?4u:16u)&&found==generic_flow_cache.end()){
            auto victim=generic_flow_cache.begin();for(auto it=generic_flow_cache.begin();it!=generic_flow_cache.end();++it)if(it->second.used<victim->second.used)victim=it;
            generic_flow_cache.erase(victim);
        }
        auto& cached=generic_flow_cache[&i];cached={owner,std::move(plan),++generic_flow_clock};
        return use(*cached.plan);
    }
    return use(*plan);
}
