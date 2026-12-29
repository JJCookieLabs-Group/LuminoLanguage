// Experimental Generic boxed-register function frame. Compile the existing
// Generic bytecode, not Optimized recipes. Eligibility is decided before any
// effects; once entered this executor never replays an observable operation.
// Local binding slots preserve exact Value ownership/alias semantics.
struct GenericFramePlan {
    using O=lvm::Op;
    enum class K:uint8_t{Generic,Declare,Load,Store,Compound,DirectCall,MemberCall,Jump,FalseKeep,TrueKeep,FalsePop,Count,EnterEach,EachAppend,EachCount,Search,Clear,Return};
    struct Ref {size_t slot=SIZE_MAX;string name;bool local()const{return slot!=SIZE_MAX;}};
    struct Slot {string type;bool constant=false;};
    struct Operand {Ref ref;V literal;bool constant=false;};
    struct Search {
        Ref index;Operand bound,step,left,right,comparison,return_value;
        const lvm::Instruction *guard=nullptr,*update=nullptr,*arithmetic=nullptr,*predicate=nullptr,*pred_first=nullptr,*ifblock=nullptr,*ret=nullptr,*update_first=nullptr;
        size_t pred_count=0,ret_count=0;
    };
    struct CountPlan {Ref dest;Operand target;string type;const lvm::Instruction* update=nullptr;const lvm::Instruction* ifblock=nullptr;const lvm::Instruction* action_first=nullptr;V step;bool positive=true;};
    struct Ins {K kind=K::Generic;const lvm::Instruction* source=nullptr;Ref ref;size_t arg=0;string tag;bool logical=true;};
    shared_ptr<lvm::Function> owner;
    vector<Ins> code;vector<Slot> slots;vector<map<string,size_t>> names;vector<Search> searches;vector<CountPlan> counts;
    bool bad=false,collection=false,unique_pipeline=false;
    explicit GenericFramePlan(shared_ptr<lvm::Function> f):owner(std::move(f)){names.emplace_back();}
    static bool known(const string& type){
        string_view t=type;auto sep=t.find(':');if(sep!=string_view::npos)t=t.substr(sep+1);
        return t=="any"||t=="int"||t=="float"||t=="bool"||t=="string"||t=="str"||t=="lst"||t=="dct"||
               t=="void"||t=="VOID"||t=="tuple"||t=="set"||t=="byte"||t=="bytes"||t=="complex"||t=="char";
    }
    Ref lookup(const string& name){
        for(auto it=names.rbegin();it!=names.rend();++it){auto p=it->find(name);if(p!=it->end())return {p->second,name};}
        return {SIZE_MAX,name};
    }
    size_t add_slot(const string& name,const string& type,bool constant){
        if(!known(type)||slots.size()>=64||names.back().count(name)){bad=true;return 0;}
        auto n=slots.size();slots.push_back({type,constant});names.back()[name]=n;return n;
    }
    size_t emit(K k,const lvm::Instruction* src=nullptr,bool logical=true){
        if(code.size()>=1024)bad=true;
        Ins i;i.kind=k;i.source=src;i.logical=logical;code.push_back(std::move(i));return code.size()-1;
    }
    void block(const lvm::P& p){
        names.emplace_back();lower(p);
        for(auto& [n,slot]:names.back()){auto z=emit(K::Clear,nullptr,false);code[z].arg=slot;}
        names.pop_back();
    }
    static bool member_allowed(const lvm::CallSite& site){
        if(site.kind!=lvm::CallSite::Member||site.direct_attr||!site.receiver)return false;
        auto& n=site.name;
        if(n=="len"||n=="sort"||n=="reverse"||n=="pop"||n=="copy"||n=="deepCopy")return site.args.empty();
        if(n!="append"&&n!="contains"&&n!="isqrt"&&n!="sqrt"&&n!="abs"&&n!="fabs"&&n!="floor"&&n!="ceil")return false;
        if(site.args.size()!=1||site.args[0].named||!site.args[0].code)return false;
        // The existing append path evaluates a simple argument after resolving
        // the receiver; no deferred callback or caller-scope parameter.
        const auto& a=site.args[0].code->ins;
        return a.size()==1&&(a[0].op==O::Load||a[0].op==O::Const);
    }
    bool operand(const lvm::Instruction& i,Operand& out){
        if(i.op==O::Const){out.literal=i.constant;out.constant=true;return true;}
        if(i.op==O::Load){out.ref=lookup(i.t);return true;}
        return false;
    }
    void lower_search(const lvm::Instruction& i){
        using B=lvm::ScalarOp;
        if(i.blocks.size()!=4||!i.blocks[1]||!i.blocks[2]||!i.blocks[3]){bad=true;return;}
        const auto& c=i.blocks[1]->ins;const auto& u=i.blocks[2]->ins;const auto& body=i.blocks[3]->ins;
        if(c.size()!=3||u.size()!=2||body.size()!=1||c[0].op!=O::Load||c[2].op!=O::Binary||
           c[2].scalar<B::Eq||c[2].scalar>B::Ge||u[1].op!=O::CompoundName||
           (u[1].scalar!=B::Add&&u[1].scalar!=B::Sub)||u[1].t!=c[0].t||
           body[0].op!=O::IfBlock||body[0].blocks.size()!=2||!body[0].blocks[0]||!body[0].blocks[1]){bad=true;return;}
        const auto& pred=body[0].blocks[0]->ins;const auto& ret=body[0].blocks[1]->ins;
        if((pred.size()!=3&&pred.size()!=5)||pred.back().op!=O::Binary||pred.back().scalar<B::Eq||pred.back().scalar>B::Ge||
           (pred.size()==5&&(pred[2].op!=O::Binary||pred[2].scalar==B::Other))||
           (ret.size()!=1&&ret.size()!=2)||ret.back().op!=O::Signal||ret.back().t!="return"||ret.back().count!=ret.size()-1){bad=true;return;}
        emit(K::EnterEach,&i);
        names.emplace_back();lower(i.blocks[0]);
        Search search;search.index=lookup(c[0].t);
        if(!search.index.local()||slots[search.index.slot].constant||
           !operand(c[1],search.bound)||!operand(u[0],search.step)||
           !operand(pred[0],search.left)||!operand(pred[1],search.right)||
           (pred.size()==5&&!operand(pred[3],search.comparison))||
           (ret.size()==2&&!operand(ret[0],search.return_value))){bad=true;names.pop_back();return;}
        search.guard=&c[2];search.update=&u[1];search.update_first=&u[0];search.ifblock=&body[0];search.arithmetic=pred.size()==5?&pred[2]:nullptr;
        search.predicate=&pred.back();search.pred_first=&pred.front();search.ret=&ret.front();search.pred_count=pred.size();search.ret_count=ret.size();
        auto z=emit(K::Search,&i,false);code[z].arg=searches.size();searches.push_back(std::move(search));collection=true;
        for(auto& [n,slot]:names.back()){auto clear=emit(K::Clear,nullptr,false);code[clear].arg=slot;}
        names.pop_back();
    }
    bool lower_count(const lvm::Instruction& i){
        if(i.blocks.size()!=2||!i.blocks[1]||i.blocks[1]->ins.size()!=1)return false;
        const auto& block=i.blocks[1]->ins[0];
        if(block.op!=O::IfBlock||block.blocks.size()!=2||!block.blocks[0]||!block.blocks[1])return false;
        const auto& pred=block.blocks[0]->ins;const auto& action=block.blocks[1]->ins;
        if(pred.size()!=3||pred[0].op!=O::Load||pred[0].t!=i.t||pred[2].op!=O::Binary||
           (pred[2].t!="in"&&pred[2].t!="NOT in")||action.size()!=2||action[0].op!=O::Const||
           action[1].op!=O::CompoundName||action[1].t==i.t||
           (pred[1].op==O::Load&&(pred[1].t==i.t||pred[1].t==action[1].t))||
           has(i.names,"const")||has(i.names,"tmp")||!known(dtype(i.names)))return false;
        CountPlan plan;plan.dest=lookup(action[1].t);plan.type=dtype(i.names);plan.update=&action[1];plan.ifblock=&block;plan.action_first=&action[0];plan.step=action[0].constant;plan.positive=pred[2].t=="in";
        if(!operand(pred[1],plan.target))return false;
        collection=true;emit(K::EnterEach,&i);lower(i.blocks[0]);
        auto z=emit(K::EachCount,&i,false);code[z].arg=counts.size();counts.push_back(std::move(plan));return true;
    }
    void lower(const lvm::P& p){
        if(!p||bad)return;
        if(p->ins.size()>1024){bad=true;return;}
        vector<size_t> positions(p->ins.size()+1);vector<pair<size_t,size_t>> jumps;
        for(size_t j=0;j<p->ins.size()&&!bad;++j){
            positions[j]=code.size();const auto& i=p->ins[j];
            switch(i.op){
            case O::Const:case O::Binary:case O::Unary:case O::Truth:case O::Pop:case O::Nop:
            case O::List:case O::Tuple:case O::Set:case O::Dict:case O::GetIndex:case O::SetIndex:case O::Format:
                emit(K::Generic,&i);break;
            case O::Load:{auto z=emit(K::Load,&i);code[z].ref=lookup(i.t);break;}
            case O::Store:case O::CompoundName:{auto z=emit(i.op==O::Store?K::Store:K::Compound,&i);code[z].ref=lookup(i.t);break;}
            case O::Declare:{
                auto t=dtype(i.names);bool constant=has(i.names,"const");
                if(has(i.names,"global")||has(i.names,"tmp")||t=="infer"||(constant&&!i.count)){bad=true;break;}
                auto slot=add_slot(i.t,t,constant);auto z=emit(K::Declare,&i);code[z].arg=slot;break;
            }
            case O::Jump:case O::JumpFalse:case O::JumpTrue:{
                auto z=emit(i.op==O::Jump?K::Jump:i.op==O::JumpFalse?K::FalseKeep:K::TrueKeep,&i);
                if(i.target>p->ins.size())bad=true;else jumps.push_back({z,i.target});break;
            }
            case O::CallNamedDirect:{auto z=emit(K::DirectCall,&i);code[z].ref=lookup(i.t);code[z].arg=i.count;break;}
            case O::Call:{
                if(!i.site||!member_allowed(*i.site)){bad=true;break;}
                collection=true;emit(K::Count,&i);
                lower(i.site->receiver);for(const auto& a:i.site->args)lower(a.code);
                auto z=emit(K::MemberCall,&i,false);code[z].tag=i.site->name;code[z].arg=i.site->args.size();break;
            }
            case O::IfBlock:{
                emit(K::Count,&i);vector<size_t> ends;
                for(size_t k=0;k+1<i.blocks.size()&&!bad;k+=2){
                    if(i.blocks[k]){
                        lower(i.blocks[k]);auto no=emit(K::FalsePop,nullptr,false);
                        block(i.blocks[k+1]);ends.push_back(emit(K::Jump,nullptr,false));code[no].arg=code.size();
                    }else block(i.blocks[k+1]);
                }
                for(auto z:ends)code[z].arg=code.size();break;
            }
            case O::Each:{
                if(lower_count(i))break;
                if(i.blocks.size()!=2||!i.blocks[1]||i.blocks[1]->ins.size()!=2){bad=true;break;}
                const auto& b=i.blocks[1]->ins;const auto& call=b[0];
                if(call.op!=O::Call||b[1].op!=O::Pop||!call.site||!member_allowed(*call.site)||
                   call.site->name!="append"||call.site->receiver->ins.size()!=1||
                   call.site->receiver->ins[0].op!=O::Load||call.site->receiver->ins[0].t==i.t||
                   call.site->args[0].code->ins[0].op!=O::Load||call.site->args[0].code->ins[0].t!=i.t||
                   has(i.names,"const")||has(i.names,"tmp")||!known(dtype(i.names))){bad=true;break;}
                collection=true;emit(K::EnterEach,&i);
                lower(i.blocks[0]);auto z=emit(K::EachAppend,&i,false);
                code[z].ref=lookup(call.site->receiver->ins[0].t);code[z].tag=dtype(i.names);break;
            }
            case O::For:lower_search(i);break;
            case O::Signal:if(i.t=="return"&&i.count<=1){auto z=emit(K::Return,&i);code[z].arg=i.count;}else bad=true;break;
            default:bad=true;break;
            }
        }
        if(bad)return;positions.back()=code.size();for(auto [z,target]:jumps)code[z].arg=positions[target];
    }
    void compile(){
        for(auto& p:owner->params){
            if(p.fallback||has(p.types,"tmp")||has(p.types,"global")){bad=true;return;}
            add_slot(p.name,dtype(p.types),has(p.types,"const"));
        }
        lower(owner->body);if(!collection)bad=true; // scalar-only paths already have specialized engines
        // Compile a pure temporary set -> list copy pipeline only if the
        // intermediate has exactly one local use, and no other work or
        // callback can observe its identity. The runtime guards actual
        // builtin identity and packed source before any effects.
        if(!bad&&code.size()==10&&code[0].kind==K::Load&&code[0].ref.local()&&code[0].ref.slot<owner->params.size()&&
           code[1].kind==K::DirectCall&&code[1].arg==1&&!code[1].ref.local()&&code[2].kind==K::Declare&&
           code[3].kind==K::Generic&&code[3].source->op==O::List&&code[3].source->count==0&&code[4].kind==K::Declare&&
           code[5].kind==K::EnterEach&&code[6].kind==K::Load&&code[6].ref.local()&&code[6].ref.slot==code[2].arg&&
           code[7].kind==K::EachAppend&&code[7].ref.local()&&code[7].ref.slot==code[4].arg&&
           (code[7].tag=="int"||code[7].tag=="any")&&code[8].kind==K::Load&&code[8].ref.local()&&code[8].ref.slot==code[4].arg&&
           code[9].kind==K::Return&&code[9].arg==1){
            auto& set_type=slots[code[2].arg].type;auto& list_type=slots[code[4].arg].type;
            unique_pipeline=(set_type=="set"||set_type=="any")&&(list_type=="lst"||list_type=="lst:any"||list_type=="lst:int");
        }
    }
    static V member_call(Runtime& rt,V obj,const string& n,A args){
        // Keep the existing generic builtin semantics; no typed recipe.
        if(n=="len"&&args.empty()){
            if(obj->type_id==LVSId::String){DepthGuard g(call_depth,512,"Recursion limit exceeded");return integer(clvs_string_length(obj));}
            if(obj->type_id==LVSId::List||obj->type_id==LVSId::Tuple||obj->type_id==LVSId::Set||obj->type_id==LVSId::Dict||obj->type_id==LVSId::Bytes){
                task_control::poll();DepthGuard g(call_depth,512,"Recursion limit exceeded");return integer(clvs_collection_size(obj));
            }
        }
        if(obj->type_id==LVSId::List){
            if(n=="append"&&args.size()==1){
                auto x=list_element(obj,args[0]);if(clvs_hash_enabled()&&x->type_id==LVSId::SmallInt)if(auto p=clvs_native_list(obj)){p->native_values.push_back(x->small_value());return val();}
                obj->a().push_back(x);return val();
            }
            if(n=="sort"&&args.empty()){
                task_control::poll();DepthGuard g(call_depth,512,"Recursion limit exceeded");
                if(clvs_hash_enabled())if(auto p=clvs_native_list(obj)){p->native_values.sort();return val();}
                auto& a=obj->a();stable_sort(a.begin(),a.end(),lessv);return val();
            }
            if(n=="pop"&&args.empty()){
                task_control::poll();DepthGuard g(call_depth,512,"Recursion limit exceeded");
                if(clvs_hash_enabled())if(auto p=clvs_native_list(obj)){auto n=p->native_values.size();if(!n)throw Error("IndexError: index out of bounds");return integer_small(p->native_values.erase_at(n-1));}
                auto& a=obj->a();if(a.empty())throw Error("IndexError: index out of bounds");auto x=a.back();a.pop_back();return x;
            }
        }
        if(obj->k()=="smanip_view"){
            if(!smanip_impl::supported(n))throw Error("smanip: unknown method "+n);
            return smanip_impl::apply(obj->parent(),n,std::move(args));
        }
        if(obj->k()=="string"&&smanip_impl::legacy(n))return smanip_impl::apply(obj,n,std::move(args));
        return rt.call(rt.member(obj,n),std::move(args));
    }
    static V direct_set(Runtime& rt,const V& src){
        auto result=val("set");
        if(clvs_hash_enabled()){
            auto dst=clvs_packed_set(result);const CLVSIntBuffer* buf=nullptr;
            if(src->type_id==LVSId::List){if(auto p=clvs_native_list(src))buf=&p->native_values;}
            if(src->type_id==LVSId::Tuple){if(auto p=clvs_native_tuple(src))buf=&p->native_values;}
            if(buf&&dst){
                if(buf->size()<=32){
                    auto& data=*dst->data;data.dense_mode=false;
                    auto& items=data.native_items;items.reserve(buf->size());
                    for(size_t j=0;j<buf->size();++j){auto key=buf->get(j);if(none_of(items.begin(),items.end(),[&](const auto& p){return p.first==key;}))items.emplace_back(key,0);}
                }else for(size_t j=0;j<buf->size();++j)dst->put(buf->get(j),0);
                return result;
            }
            if(src->type_id==LVSId::Set)if(auto p=clvs_packed_set(src);p&&dst){dst->data=p->data;return result;}
        }
        if(src->type_id==LVSId::String){
            const auto& input=src->sread();std::array<bool,128> seen{};
            for(size_t i=0;i<input.size();){
                size_t j=i+1;while(j<input.size()&&(static_cast<unsigned char>(input[j])&0xc0)==0x80)++j;
                auto byte=static_cast<unsigned char>(input[i]);
                if(j==i+1&&byte<128){
                    if(!seen[byte]){
                        seen[byte]=true;auto& cached=rt.generic_ascii_chars[byte];
                        // Shared primitive strings cannot be mutated by unique-box
                        // stores; external native plugins are excluded.
                        if(!cached)cached=text(string(1,char(byte)));
                        clvs_set_add(result,cached);
                    }
                }else clvs_set_add(result,text(input.substr(i,j-i)));
                i=j;
            }
            return result;
        }
        auto sequence=iterable(src);for(auto& x:sequence)clvs_set_add(result,x);return result;
    }
    [[gnu::noinline]] bool try_unique_pipeline(Runtime& rt,const S& lexical,const boost::container::small_vector<V,16>& values,V& result,int& at)const{
        if(!unique_pipeline||!clvs_hash_enabled())return false;
        // Peek only: an overridden, unresolved, or lazy builtin keeps original
        // execution, including the original error order.
        V target;for(auto q=lexical;q;q=q->parent()){
            if(q->resolver)return false;
            auto p=q->data.find(code[1].ref.name);if(p!=q->data.end()){target=p->second.v;break;}
        }
        if(target!=rt.local_builtin_set)return false;
        const auto& src=values[code[0].ref.slot];const CLVSIntBuffer* buf=nullptr;
        if(!src)return false;
        if(src->type_id==LVSId::List){if(auto p=clvs_native_list(src))buf=&p->native_values;}
        if(src->type_id==LVSId::Tuple){if(auto p=clvs_native_tuple(src))buf=&p->native_values;}
        auto packed_set=src->type_id==LVSId::Set?clvs_packed_set(src):nullptr;
        if(!buf&&!packed_set)return false;
        if(code[1].source->line){at=code[1].source->line;rt.line=at;}
        task_control::poll();DepthGuard guard(call_depth,512,"Recursion limit exceeded");
        // Preserve first-seen order and perform actual deduplication for every
        // input value. Omit only the nonescaping set container.
        boost::container::small_vector<int64_t,32> unique;
        if(buf){
            unique.reserve(std::min<size_t>(buf->size(),32));
            if(buf->size()<=32){
                for(size_t j=0;j<buf->size();++j){auto value=buf->get(j);if(std::find(unique.begin(),unique.end(),value)==unique.end())unique.push_back(value);}
            }else{
                unordered_set<int64_t> seen;seen.reserve(std::min<size_t>(buf->size(),256));
                for(size_t j=0;j<buf->size();++j){auto value=buf->get(j);if(seen.insert(value).second)unique.push_back(value);}
            }
        }else{auto keys=packed_set->copy_keys();unique.assign(keys.begin(),keys.end());}
        auto output=check(clvs_runtime_sequence(A{},"lst"),slots[code[4].arg].type);
        if(auto p=clvs_native_list(output)){
            for(auto value:unique)p->native_values.push_back(value);
        }else{
            for(auto value:unique)output->a().push_back(list_element(output,integer_small(value)));
        }
        uint64_t logical=0;for(auto& i:code)if(i.logical)++logical;
        rt.lvm_instructions+=logical+4*unique.size();++rt.lvm_generic_loops;
        if(code[8].source->line){at=code[8].source->line;rt.line=at;}
        result=std::move(output);return true;
    }
    [[gnu::noinline]] V execute(Runtime& rt,const V& f,std::span<const V> args)const{
        boost::container::small_vector<V,16> values(slots.size());
        for(size_t j=0;j<args.size();++j)values[j]=check(args[j],slots[j].type);
        auto lexical=f->scope();
        boost::container::small_vector<V,8> stack;
        auto read=[&](const Ref& ref)->V{
            if(!ref.local())return lexical->get(ref.name);
            auto v=values[ref.slot];if(!v||v->type_id==LVSId::Unset)throw Error("uninitialized variable "+ref.name);return v;
        };
        auto pop=[&](){if(stack.empty())throw Error("LVM stack underflow");V v=std::move(stack.back());stack.pop_back();return v;};
        auto take=[&](size_t n){if(n>stack.size())throw Error("LVM stack underflow");A a(make_move_iterator(stack.end()-n),make_move_iterator(stack.end()));stack.resize(stack.size()-n);return a;};
        size_t pc=0;int at=owner->body&&!owner->body->ins.empty()?owner->body->ins.front().line:0;
        V result;bool returned=false;
        try{
        gc_maybe();
        if(try_unique_pipeline(rt,lexical,values,result,at)){returned=true;pc=code.size();}
        while(pc<code.size()){
            const auto& i=code[pc++];if(i.logical)++rt.lvm_instructions;
            if(i.source&&i.source->line){at=i.source->line;rt.line=at;}
            switch(i.kind){
            case K::Load:stack.push_back(read(i.ref));break;
            case K::Declare:values[i.arg]=check(pop(),slots[i.arg].type);break;
            case K::Store:case K::Compound:{
                auto rhs=pop();
                if(i.ref.local()){
                    const auto& info=slots[i.ref.slot];auto& dest=values[i.ref.slot];
                    if(i.kind==K::Store){if(info.constant)throw Error("Cannot modify constant "+i.source->t);dest=check(rhs,info.type);}
                    else{Binding b{std::move(dest),info.type,info.constant,false};try{rt.generic_compound(*i.source,b,rhs);}catch(...){dest=std::move(b.v);throw;}dest=std::move(b.v);}
                }else{auto& b=lexical->binding(i.ref.name);if(i.kind==K::Store){if(b.constant)throw Error("Cannot modify constant "+i.ref.name);b.v=check(rhs,b.type);}else rt.generic_compound(*i.source,b,rhs);}
                break;
            }
            case K::Clear:values[i.arg].reset();break;
            case K::Count:break;
            case K::EnterEach:++rt.lvm_generic_loops;break;
            case K::Jump:pc=i.arg;break;
            case K::FalseKeep:if(!rt.generic_truth(stack.back()))pc=i.arg;break;
            case K::TrueKeep:if(rt.generic_truth(stack.back()))pc=i.arg;break;
            case K::FalsePop:if(!rt.generic_truth(pop()))pc=i.arg;break;
            case K::Return:result=i.arg?pop():val();returned=true;pc=code.size();break;
            case K::DirectCall:{
                auto target=read(i.ref);
                if(i.source->u=="direct"&&target->type_id==LVSId::Function&&!target->bytecode()->module.empty())throw Error("use pkgExtension.method(name, tuple) for package methods");
                if(i.arg>stack.size())throw Error("LVM stack underflow");
                if(target==rt.local_builtin_set&&i.arg==1){
                    const auto& arg=stack.back();
                    if(arg->type_id==LVSId::String||arg->type_id==LVSId::List||arg->type_id==LVSId::Tuple||arg->type_id==LVSId::Set){
                        task_control::poll();DepthGuard guard(call_depth,512,"Recursion limit exceeded");
                        auto result=direct_set(rt,arg);stack.pop_back();stack.push_back(std::move(result));break;
                    }
                }
                if(!rt.vm_enabled&&target->type_id==LVSId::Function&&!target->bytecode()->virtual_body&&!target->bytecode()->fast_body&&target->bytecode()->params.size()==i.arg){
                    task_control::poll();DepthGuard guard(call_depth,512,"Recursion limit exceeded");
                    auto base=stack.size()-i.arg;V quick;
                    if(rt.try_generic_frame(target,std::span<const V>(i.arg?stack.data()+base:nullptr,i.arg),quick)){
                        stack.resize(base);stack.push_back(std::move(quick));break;
                    }
                }
                auto a=take(i.arg);stack.push_back(rt.call(std::move(target),std::move(a)));break;
            }
            case K::MemberCall:{auto a=take(i.arg);auto obj=pop();stack.push_back(member_call(rt,std::move(obj),i.tag,std::move(a)));break;}
            case K::Search:{
                using B=lvm::ScalarOp;const auto& q=searches[i.arg];auto& dest=values[q.index.slot];const auto& info=slots[q.index.slot];
                auto read_operand=[&](const Operand& o){return o.constant?o.literal:read(o.ref);};
                // Peeking never resolves lazily, throws or touches state. On a
                // failed dynamic proof the boxed search runs directly.
                auto peek=[&](const Operand& o)->V{
                    if(o.constant)return o.literal;
                    if(o.ref.local())return values[o.ref.slot];
                    for(auto p=lexical;p;p=p->parent()){
                        if(p->resolver)return {};
                        auto it=p->data.find(o.ref.name);if(it!=p->data.end())return it->second.v;
                    }return {};
                };
                auto small=[](const V& v){return v&&v->type_id==LVSId::SmallInt;};
                auto same_index=[&](const Operand& o){return !o.constant&&o.ref.local()&&o.ref.slot==q.index.slot;};
                auto bv=peek(q.bound),sv=peek(q.step),lv=peek(q.left),cv=peek(q.comparison);
                bool run_boxed=true;
                if(q.arithmetic&&q.arithmetic->scalar==B::Mod&&q.update->scalar==B::Add&&
                   (q.guard->scalar==B::Lt||q.guard->scalar==B::Le)&&
                   (q.predicate->scalar==B::Eq||q.predicate->scalar==B::Ne)&&
                   !same_index(q.bound)&&!same_index(q.step)&&!same_index(q.left)&&same_index(q.right)&&!same_index(q.comparison)&&
                   (info.type=="int"||info.type=="any")&&small(dest)&&small(bv)&&small(sv)&&small(lv)&&small(cv)&&
                   dest->small_value()>0&&sv->small_value()>0&&lv->small_value()>=0){
                    auto x=dest->small_value(),bound=bv->small_value(),step=sv->small_value(),dividend=lv->small_value(),target=cv->small_value();
                    auto out=q.guard->scalar==B::Le?
                        (q.predicate->scalar==B::Eq?rt.template generic_remainder_search<true,true>(x,bound,step,dividend,target):rt.template generic_remainder_search<true,false>(x,bound,step,dividend,target)):
                        (q.predicate->scalar==B::Eq?rt.template generic_remainder_search<false,true>(x,bound,step,dividend,target):rt.template generic_remainder_search<false,false>(x,bound,step,dividend,target));
                    if(out.completed){Binding b{std::move(dest),info.type,false,false};rt.store_register(*q.update,b,RegisterValue::integer(out.index));dest=std::move(b.v);}
                    rt.lvm_instructions+=out.completed*(3+1+q.pred_count+2);
                    if(out.state==decltype(out)::Found){
                        rt.lvm_instructions+=3+1+q.pred_count+q.ret_count;
                        if(q.ret->line){at=q.ret->line;rt.line=at;}
                        result=q.ret_count==1?val():read_operand(q.return_value);returned=true;pc=code.size();run_boxed=false;
                    }else if(out.state==decltype(out)::Done){rt.lvm_instructions+=3;run_boxed=false;}
                }
                if(run_boxed){
                    for(;;){
                        if(i.source->line){at=i.source->line;rt.line=at;}
                        rt.lvm_instructions+=3;
                        auto guard_left=read(q.index);auto guard_right=read_operand(q.bound);
                        auto cond=rt.generic_binary(*q.guard,std::move(guard_left),std::move(guard_right));
                        if(!rt.generic_truth(cond))break;
                        rt.lvm_instructions+=1+q.pred_count;
                        if(q.ifblock->line){at=q.ifblock->line;rt.line=at;}
                        if(q.pred_first->line){at=q.pred_first->line;rt.line=at;}
                        auto lhs=read_operand(q.left);auto rhs=read_operand(q.right);
                        if(q.arithmetic){lhs=rt.generic_binary(*q.arithmetic,std::move(lhs),std::move(rhs));rhs=read_operand(q.comparison);}
                        if(rt.generic_truth(rt.generic_binary(*q.predicate,std::move(lhs),std::move(rhs)))){
                            rt.lvm_instructions+=q.ret_count;
                            if(q.ret->line){at=q.ret->line;rt.line=at;}
                            result=q.ret_count==1?val():read_operand(q.return_value);returned=true;pc=code.size();break;
                        }
                        if(q.update_first->line){at=q.update_first->line;rt.line=at;}
                        auto step=read_operand(q.step);rt.lvm_instructions+=2;
                        Binding b{std::move(dest),info.type,info.constant,false};try{rt.generic_compound(*q.update,b,step);}catch(...){dest=std::move(b.v);throw;}dest=std::move(b.v);
                    }
                }
                break;
            }
            case K::EachCount:{
                using B=lvm::ScalarOp;const auto& q=counts[i.arg];auto src=pop();bool done=false;
                auto needle=[&](){return q.target.constant?q.target.literal:read(q.target.ref);};
                // Dynamic guard: only a local scalar destination and builtin
                // string or pure string-set membership. Empty iteration does
                // not resolve a name that the original loop never evaluates.
                if(src->type_id==LVSId::String&&src->sread().empty())break;
                if(src->type_id==LVSId::String&&q.dest.local()&&
                   (q.type=="char"||q.type=="string"||q.type=="str"||q.type=="any")&&
                   q.step&&q.step->type_id==LVSId::SmallInt&&
                   (q.update->scalar==B::Add||q.update->scalar==B::Sub)){
                    auto& destination=values[q.dest.slot];const auto& info=slots[q.dest.slot];
                    V target;
                    if(q.target.constant)target=q.target.literal;
                    else if(q.target.ref.local())target=values[q.target.ref.slot];
                    else for(auto p=lexical;p;p=p->parent()){
                        if(p->resolver)break;auto it=p->data.find(q.target.ref.name);if(it!=p->data.end()){target=it->second.v;break;}
                    }
                    const auto& input=src->sread();
                    if(target&&destination&&destination->type_id==LVSId::SmallInt&&!info.constant&&(info.type=="int"||info.type=="any")){
                        int64_t total=destination->small_value(),step=q.step->small_value(),delta,worst;
                        if(input.size()<=uint64_t(INT64_MAX)&&scalar_int(B::Mul,step,static_cast<int64_t>(input.size()),delta)&&scalar_int(q.update->scalar,total,delta,worst)){
                            std::array<unsigned char,256> ascii{};vector<std::string_view> multi;
                            bool string_target=target->type_id==LVSId::String,valid=string_target;
                            if(string_target)for(unsigned char byte:target->sread())ascii[byte]=1;
                            else if(target->type_id==LVSId::Set&&!clvs_packed_set(target)&&!clvs_frozen_flat(target)){
                                valid=true;auto items=clvs_sequence(target);
                                for(const auto& item:items){if(item->type_id!=LVSId::String){valid=false;break;}const auto& v=item->sread();if(v.size()==1)ascii[static_cast<unsigned char>(v[0])]=1;else multi.emplace_back(v);}
                            }
                            if(valid){
                                bool changed=false;uint64_t groups=0,matches=0;
                                for(size_t j=0;j<input.size();){
                                    size_t k=j+1;while(k<input.size()&&(static_cast<unsigned char>(input[k])&0xc0)==0x80)++k;
                                    auto group=std::string_view(input).substr(j,k-j);
                                    bool found=k==j+1?ascii[static_cast<unsigned char>(input[j])]!=0:
                                        string_target?target->sread().find(group)!=string::npos:std::find(multi.begin(),multi.end(),group)!=multi.end();
                                    ++groups;if(found==q.positive){total=q.update->scalar==B::Add?total+step:total-step;changed=true;++matches;}j=k;
                                }
                                rt.lvm_instructions+=groups*4+matches*2;
                                if(changed){Binding b{std::move(destination),info.type,false,false};rt.store_register(*q.update,b,RegisterValue::integer(total));destination=std::move(b.v);}
                                done=true;
                            }
                        }
                    }
                }
                if(!done){
                    auto snapshot=iterable(src);
                    for(auto& item:snapshot){
                        if(i.source->line){at=i.source->line;rt.line=at;}
                        auto value=check(item,q.type);
                        if(q.ifblock->line){at=q.ifblock->line;rt.line=at;}
                        auto target=needle();rt.lvm_instructions+=4;
                        if(contains(target,value)==q.positive){
                            if(q.action_first->line){at=q.action_first->line;rt.line=at;}
                            rt.lvm_instructions+=2;
                            if(q.dest.local()){const auto& info=slots[q.dest.slot];auto& dest=values[q.dest.slot];Binding b{std::move(dest),info.type,info.constant,false};try{rt.generic_compound(*q.update,b,q.step);}catch(...){dest=std::move(b.v);throw;}dest=std::move(b.v);}
                            else rt.generic_compound(*q.update,lexical->binding(q.dest.name),q.step);
                        }
                    }
                }
                break;
            }
            case K::EachAppend:{
                auto src=pop();bool done=false;
                if(clvs_hash_enabled()&&i.ref.local()&&(i.tag=="int"||i.tag=="any")){
                    const CLVSIntBuffer* buf=nullptr;
                    if(src->type_id==LVSId::List){if(auto p=clvs_native_list(src))buf=&p->native_values;}
                    if(src->type_id==LVSId::Tuple){if(auto p=clvs_native_tuple(src))buf=&p->native_values;}
                    auto packed_set=src->type_id==LVSId::Set?clvs_packed_set(src):nullptr;
                    if((buf&&buf->size()>0)||(packed_set&&clvs_collection_size(src)>0)){
                        auto dst=read(i.ref);auto typed=dynamic_cast<const LVSTypedList*>(dst.get());
                        if(dst->type_id==LVSId::List)if(auto packed=clvs_native_list(dst);packed&&(!typed||typed->element_type=="int"||typed->element_type=="any")){
                            if(buf){CLVSIntBuffer snapshot=*buf;for(size_t j=0;j<snapshot.size();++j){packed->native_values.push_back(snapshot.get(j));rt.lvm_instructions+=4;}done=true;}
                            else if(packed_set){auto keys=packed_set->copy_keys();for(auto key:keys){packed->native_values.push_back(key);rt.lvm_instructions+=4;}done=true;}
                        }
                    }
                }
                if(!done){
                    auto items=iterable(src);
                    for(auto& item:items){
                        if(i.source->line){at=i.source->line;rt.line=at;}
                        auto value=check(item,i.tag);const auto& inner=i.source->blocks[1]->ins[0];
                        if(inner.line){at=inner.line;rt.line=at;}
                        auto dst=read(i.ref);member_call(rt,std::move(dst),"append",A{std::move(value)});rt.lvm_instructions+=4;
                    }
                }
                break;
            }
            case K::Generic:{
                const auto& q=*i.source;
                switch(q.op){
                case O::Const:stack.push_back(q.constant);break;
                case O::Binary:{auto b=pop(),a=pop();stack.push_back(rt.generic_binary(q,std::move(a),std::move(b)));break;}
                case O::Unary:{auto v=pop();if(q.t=="NOT"||q.t=="!")stack.push_back(make_lumino_bool(!truth(v)));else if(q.t=="BNOT")stack.push_back(integer(~asint(v)));else if(q.t=="+")stack.push_back(v);else if(v->type_id==LVSId::Float)stack.push_back(num(-v->d()));else stack.push_back(op("-",integer_small(0),v));break;}
                case O::Truth:stack.push_back(make_lumino_bool(truth(pop())));break;
                case O::Pop:pop();break;
                case O::List:case O::Tuple:stack.push_back(clvs_runtime_sequence(take(q.count),q.op==O::List?"lst":"tuple"));break;
                case O::Set:{auto a=take(q.count);auto v=val("set");for(auto& x:a)clvs_set_add(v,x);stack.push_back(v);break;}
                case O::Dict:{auto a=take(q.count);auto v=val("dct");for(size_t k=0;k<a.size();k+=2)dictput(v,a[k],a[k+1]);stack.push_back(v);break;}
                case O::GetIndex:{auto k=pop(),v=pop();stack.push_back(indexv(v,k));break;}
                case O::SetIndex:{auto k=pop(),v=pop(),rhs=pop();rt.set_index(v,k,rhs);break;}
                case O::Format:{auto a=take(q.count);string text_value;for(auto& v:a){if(v->type_id==LVSId::String)text_value+=v->sread();else if(v->type_id==LVSId::SmallInt)append_small_int(text_value,v->small_value());else text_value+=show(v);}stack.push_back(text(std::move(text_value)));break;}
                case O::Nop:break;
                default:throw Error("invalid Generic frame bytecode");
                }break;
            }
            }
        }
        }catch(const LocatedError&){throw;}catch(const Error& e){throw LocatedError(e.what(),at?at:rt.line);}catch(const std::out_of_range&){throw LocatedError("IndexError: argument or index out of range",at?at:rt.line);}
        return check(returned?std::move(result):val(),owner->ret);
    }
};
// Bounded private compile-plan cache. Values, caller/closure scopes and
// bindings are never stored across calls. Unsupported plans are cached too.
map<const lvm::Function*,shared_ptr<GenericFramePlan>> generic_frame_cache;
std::array<V,128> generic_ascii_chars{};
[[gnu::noinline,gnu::cold]] bool try_generic_frame(const V& f,std::span<const V> args,V& out){
    if(clvs_external_native||lumino_debug::active()||task_control::current)return false;
    const auto& def=f->bytecode();
    if(!def||def->cls||!def->module.empty()||args.size()!=def->params.size())return false;
    for(const auto& arg:args)if(arg->k()=="named")return false;
    for(auto q=f->scope();q;q=q->parent())if(q->resolver)return false;
    shared_ptr<GenericFramePlan> plan;
    auto it=generic_frame_cache.find(def.get());
    if(it!=generic_frame_cache.end())plan=it->second;
    else{
        plan=make_shared<GenericFramePlan>(def);plan->compile();
        if(generic_frame_cache.size()>=32)generic_frame_cache.erase(generic_frame_cache.begin());
        generic_frame_cache.emplace(def.get(),plan);
    }
    if(plan->bad)return false;
    // In Optimized mode retain existing typed loop selection inside the
    // ordinary function before the adaptive fallback. A collection-only
    // frame without loops remains eligible.
    if(vm_enabled&&std::any_of(plan->code.begin(),plan->code.end(),[](const auto& i){return i.kind==GenericFramePlan::K::EnterEach;}))return false;
    out=plan->execute(*this,f,args);return true;
}
