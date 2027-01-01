// The detached local-register executor is used only after guarded lexical
// call-graph validation. No local scope can escape this subset.
V local_lookup(const S& scope,const string& name){
    for(auto p=scope;p;p=p->parent()){
        auto it=p->data.find(name);if(it!=p->data.end())return it->second.v;
        if(p->resolver)return {};
    }return {};
}
bool prefer_typed_numeric_loop(const V& f,std::span<const V> args){
    const auto& code=*f->bytecode()->local_code;
    if(!code.externals.empty()||!code.scans.empty()||!code.strides.empty())return false;
    bool lists=false;
    for(auto t:code.types){
        if(t==lvm_local::Type::IntList){lists=true;continue;}
        if(t!=lvm_local::Type::Int&&t!=lvm_local::Type::Bool&&t!=lvm_local::Type::Any&&t!=lvm_local::Type::Float)return false;
    }
    if(lists){
        // Typed loop plans support integer list reads, writes, length and pop.
        // Keep local foreach/list literal handling where a typed loop cannot.
        bool loop=false;
        for(const auto& in:code.ins){
            if(in.op==lvm_local::Op::EachCollectionStart||in.op==lvm_local::Op::EachCollectionNext||
               in.op==lvm_local::Op::Dict)return false;
            if(in.op==lvm_local::Op::LoopStart)loop=true;
            if(in.op==lvm_local::Op::Member){
                const auto& site=code.sites[in.a];
                if(site.name!="len"&&site.name!="sort"&&site.name!="append"&&site.name!="pop")return false;
            }
            if(in.op==lvm_local::Op::Call){
                auto target=local_lookup(f->scope(),code.sites[in.a].name);
                if(!target||target->type_id!=LVSId::Function||!target->bytecode()->inline_int)return false;
            }
        }
        if(loop)return true;
    }
    // Keep the existing tight typed plan for scalar loops whose calls all
    // have a proven inline recipe; otherwise the local VM would box or
    // dispatch an otherwise inlinable call at every iteration.
    if(!code.sites.empty()){
        for(const auto& site:code.sites){
            if(site.member||site.name.empty())return false;
            auto target=local_lookup(f->scope(),site.name);
            if(!target||target->type_id!=LVSId::Function||!target->bytecode()->inline_int)return false;
        }
        if(!code.acyclic)return true;
        return false;
    }
    // A nested primitive loop benefits from compiling its entire control flow.
    // Avoid selecting this path for calls, collections or non-scalar locals.
    for(size_t j=0;j<code.ins.size();++j){
        auto& i=code.ins[j];if(i.op!=lvm_local::Op::Jump||i.jump>=j)continue;
        for(size_t k=i.jump;k<j;++k){
            auto& in=code.ins[k];
            if(in.op==lvm_local::Op::Jump&&in.jump>=i.jump&&in.jump<k)return true;
        }
    }
    for(const auto& hint:code.long_scalar_loops){
        auto limit=hint.limit;
        if(hint.limit_param!=UINT16_MAX){
            if(hint.limit_param>=args.size()||args[hint.limit_param]->type_id!=LVSId::SmallInt)continue;
            limit=args[hint.limit_param]->small_value();
        }
        long double distance=hint.step>0?static_cast<long double>(limit)-hint.start:static_cast<long double>(hint.start)-limit;
        if(distance>static_cast<long double>(4096)*std::abs(static_cast<long double>(hint.step)))return true;
    }
    return false;
}
bool local_guard(const V& f,boost::container::small_vector<const Value*,16>& seen){
    if(f->type_id!=LVSId::Function||!f->bytecode()->local_code||!f->bytecode()->module.empty())return false;
    if(std::find(seen.begin(),seen.end(),f.get())!=seen.end())return true;
    if(seen.size()>=16)return false;
    seen.push_back(f.get());auto& code=*f->bytecode()->local_code;
    for(const auto& name:code.externals){auto v=local_lookup(f->scope(),name);if(!v||v->type_id==LVSId::Unset)return false;}
    for(const auto& site:code.sites){
        if(!site.member&&!site.name.empty()){
            auto target=local_lookup(f->scope(),site.name);if(!target)return false;
            if(target==local_builtin_set&&site.args.size()==1)continue;
            if(site.requires_builtin_set)return false;
            if(target->type_id!=LVSId::Function||target->bytecode()->params.size()!=site.args.size()||!local_guard(target,seen))return false;
        }
        if(!site.math_receiver.empty()){
            auto target=local_lookup(f->scope(),site.math_receiver);auto it=modules.find("math");
            if(it==modules.end()||target!=it->second||!target->ready()||site.args.size()!=1)return false;
        }
    }
    return true;
}
static void local_binary(lvm_local::Cell& d,lvm_local::Bin op,const lvm_local::Cell& x,const lvm_local::Cell& y){
    using B=lvm_local::Bin;using K=lvm_local::Kind;
    if((op==B::In||op==B::NotIn)&&x.kind==K::Int&&y.kind==K::Object&&clvs_hash_enabled()){
        if(y.object->type_id==LVSId::Dict){d.put_bool((clvs_dict_find_small(y.object,x.integer)!=clvs_missing)==(op==B::In));return;}
        if(y.object->type_id==LVSId::List)if(auto p=clvs_native_list(y.object)){d.put_bool(p->native_values.contains(x.integer)==(op==B::In));return;}
    }
    if(x.kind==K::Int&&y.kind==K::Int){
        auto a=x.integer,b=y.integer;int64_t r=0;
        switch(op){
#if defined(__GNUC__) || defined(__clang__)
        case B::Add:if(!__builtin_add_overflow(a,b,&r)){d.put_int(r);return;}break;
        case B::Sub:if(!__builtin_sub_overflow(a,b,&r)){d.put_int(r);return;}break;
        case B::Mul:if(!__builtin_mul_overflow(a,b,&r)){d.put_int(r);return;}break;
#endif
        case B::Mod:case B::FloorDiv:if(b&&(a!=INT64_MIN||b!=-1)){
            int64_t q=a/b,m=a%b;if(m&&((m<0)!=(b<0))){--q;m+=b;}
            d.put_int(op==B::Mod?m:q);return;}break;
        case B::Eq:d.put_bool(a==b);return;case B::Ne:d.put_bool(a!=b);return;
        case B::Lt:d.put_bool(a<b);return;case B::Le:d.put_bool(a<=b);return;
        case B::Gt:d.put_bool(a>b);return;case B::Ge:d.put_bool(a>=b);return;
        case B::BitAnd:d.put_int(a&b);return;case B::BitOr:d.put_int(a|b);return;case B::BitXor:d.put_int(a^b);return;
        default:break;}
    }
    if(x.kind==K::Bool&&y.kind==K::Bool&&(op==B::Eq||op==B::Ne)){d.put_bool((x.integer==y.integer)==(op==B::Eq));return;}
    if(x.kind==K::Object&&y.kind==K::Object&&x.object->type_id==LVSId::String&&y.object->type_id==LVSId::String&&(op==B::Eq||op==B::Ne)){
        d.put_bool((x.object->sread()==y.object->sread())==(op==B::Eq));return;
    }
    d.put(::op(lvm_local::spelling(op),x.box(),y.box()));
}
static bool local_compare(lvm_local::Bin op,const lvm_local::Cell& x,const lvm_local::Cell& y){
    using K=lvm_local::Kind;using B=lvm_local::Bin;
    if(x.kind==K::Int&&y.kind==K::Int){
        auto a=x.integer,b=y.integer;
        switch(op){case B::Eq:return a==b;case B::Ne:return a!=b;case B::Lt:return a<b;case B::Le:return a<=b;case B::Gt:return a>b;case B::Ge:return a>=b;default:break;}
    }
    lvm_local::Cell result;local_binary(result,op,x,y);return result.truthy();
}
// Iteration is ordered and snapshot-based, also when the source aliases the
// destination. An element-type failure leaves the already appended prefix.
void local_append_each(const V& src,const V& dst,lvm_local::Type type){
    if(dst->type_id!=LVSId::List)throw Error("expected lst");
    if(clvs_hash_enabled()&&(type==lvm_local::Type::Int||type==lvm_local::Type::Any)){
        if(auto packed=clvs_native_list(dst)){
            auto typed=dynamic_cast<const LVSTypedList*>(dst.get());
            if(!typed||typed->element_type=="int"||typed->element_type=="any"){
                if(auto table=clvs_packed_set(src)){
                    auto keys=table->copy_keys();
                    for(auto key:keys)packed->native_values.push_back(key);
                    return;
                }
                const CLVSIntBuffer* buffer=nullptr;
                if(src->type_id==LVSId::List){if(auto p=clvs_native_list(src))buffer=&p->native_values;}
                if(src->type_id==LVSId::Tuple){if(auto p=clvs_native_tuple(src))buffer=&p->native_values;}
                if(buffer){CLVSIntBuffer snapshot=*buffer;for(size_t j=0;j<snapshot.size();++j)packed->native_values.push_back(snapshot.get(j));return;}
            }
        }
    }
    auto snapshot=iterable(src);
    for(auto& value:snapshot){
        clvs_list_append(dst,check(value,lvm_local::spelling(type)));
    }
}
size_t local_count_each(const V& src,const V& target,bool positive){
    const auto& text_value=src->sread();size_t count=0;
    // UTF-8 groups use exactly the same continuation-byte rule as iterable().
    if(target->type_id==LVSId::String){
        const auto& needles=target->sread();for(size_t i=0;i<text_value.size();){
            size_t j=i+1;while(j<text_value.size()&&(static_cast<unsigned char>(text_value[j])&0xc0)==0x80)++j;
            bool found=needles.find(std::string_view(text_value).substr(i,j-i))!=string::npos;
            count+=(found==positive);i=j;
        }return count;
    }
    // A pure string set admits a byte lookup table and non-ASCII string views.
    // Mixed/non-comparable values use the ordinary checked containment path.
    if(target->type_id==LVSId::Set&&!clvs_packed_set(target)){
        auto items=clvs_sequence(target);bool all_strings=true;
        for(const auto& v:items)if(v->type_id!=LVSId::String){all_strings=false;break;}
        if(all_strings){
            std::array<unsigned char,256> ascii{};
            vector<std::string_view> multi;
            for(const auto& v:items){const auto& k=v->sread();if(k.size()==1)ascii[static_cast<unsigned char>(k[0])]=1;else multi.emplace_back(k);}
            for(size_t i=0;i<text_value.size();){
                size_t j=i+1;while(j<text_value.size()&&(static_cast<unsigned char>(text_value[j])&0xc0)==0x80)++j;
                bool found=j==i+1?ascii[static_cast<unsigned char>(text_value[i])]!=0:
                    std::find(multi.begin(),multi.end(),std::string_view(text_value).substr(i,j-i))!=multi.end();
                count+=(found==positive);i=j;
            }return count;
        }
    }
    for(size_t i=0;i<text_value.size();){
        size_t j=i+1;while(j<text_value.size()&&(static_cast<unsigned char>(text_value[j])&0xc0)==0x80)++j;
        count+=(contains(target,text(text_value.substr(i,j-i)))==positive);i=j;
    }return count;
}
static void local_stride(const lvm_local::Stride& s,lvm_local::Cell* r){
    using K=lvm_local::Kind;using B=lvm_local::Bin;using C=lvm_local::Cell;
    auto& counter=r[s.counter];auto& acc=r[s.accumulator];auto& bound=r[s.limit];auto& rhs=r[s.value];
    C step;step.put_int(s.step);
#if defined(__GNUC__) || defined(__clang__)
    if(counter.kind==K::Int&&acc.kind==K::Int&&bound.kind==K::Int&&rhs.kind==K::Int){
        int64_t i=counter.integer,total=acc.integer,limit=bound.integer,source=rhs.integer;
        bool up=s.condition==B::Lt||s.condition==B::Le,inclusive=s.condition==B::Le||s.condition==B::Ge;
        while(up?(inclusive?i<=limit:i<limit):(inclusive?i>=limit:i>limit)){
            int64_t v=s.value==s.counter?i:s.value==s.accumulator?total:source,z;
            bool over=s.operation==B::Add?__builtin_add_overflow(total,v,&z):
                s.operation==B::Sub?__builtin_sub_overflow(total,v,&z):__builtin_mul_overflow(total,v,&z);
            if(over){counter.put_int(i);acc.put_int(total);goto slow;}
            total=z;if(__builtin_add_overflow(i,s.step,&z)){
                counter.put_int(i);acc.put_int(total);local_binary(counter,B::Add,counter,step);goto slow;
            }i=z;
        }
        counter.put_int(i);acc.put_int(total);return;
    }
#endif
slow:
    while(local_compare(s.condition,counter,bound)){
        local_binary(acc,s.operation,acc,rhs);local_binary(counter,B::Add,counter,step);
    }
}
V local_unique_list(const V& src,lvm_local::Type type){
    if(clvs_hash_enabled()&&(type==lvm_local::Type::Int||type==lvm_local::Type::Any)){
        if(auto set=clvs_packed_set(src)){DepthGuard guard(call_depth,512,"Recursion limit exceeded");return gc_make<LVSCompactIntList>(set->copy_keys());}
        const CLVSIntBuffer* buffer=nullptr;
        if(src->type_id==LVSId::List){if(auto p=clvs_native_list(src))buffer=&p->native_values;}
        if(src->type_id==LVSId::Tuple){if(auto p=clvs_native_tuple(src))buffer=&p->native_values;}
        if(buffer){
            DepthGuard guard(call_depth,512,"Recursion limit exceeded");
            vector<int64_t> out;out.reserve(buffer->size());
            if(buffer->size()<=32){
                for(size_t j=0;j<buffer->size();++j){auto value=buffer->get(j);if(std::find(out.begin(),out.end(),value)==out.end())out.push_back(value);}
            }else{
                unordered_set<int64_t> seen;seen.reserve(buffer->size());
                for(size_t j=0;j<buffer->size();++j){auto value=buffer->get(j);if(seen.insert(value).second)out.push_back(value);}
            }
            return gc_make<LVSCompactIntList>(std::move(out));
        }
    }
    auto set=call(local_builtin_set,A{src});auto result=clvs_runtime_sequence(A{},"lst");local_append_each(set,result,type);return result;
}
static bool local_unique_temp(const lvm_local::Cell& source,lvm_local::Type type,lvm_local::NativeTemp& out){
    using K=lvm_local::Kind;using T=lvm_local::Type;
    if(!clvs_hash_enabled()||(type!=T::Any&&type!=T::Int))return false;
    const CLVSIntBuffer* buffer=nullptr;const boost::container::small_vector<int64_t,16>* span=nullptr;
    V src;
    if(source.kind==K::NativeList&&!source.temporary->materialized)span=&source.temporary->values;
    else if(source.kind==K::Object||source.kind==K::NativeList){
        src=source.box();
        if(auto set=clvs_packed_set(src)){auto keys=set->copy_keys();out.values.assign(keys.begin(),keys.end());return true;}
        if(src->type_id==LVSId::List){if(auto p=clvs_native_list(src))buffer=&p->native_values;}
        if(src->type_id==LVSId::Tuple){if(auto p=clvs_native_tuple(src))buffer=&p->native_values;}
    }
    if(!span&&!buffer)return false;
    auto n=span?span->size():buffer->size();
    auto at=[&](size_t j){return span?(*span)[j]:buffer->get(j);};
    out.values.reserve(n);
    if(n<=32){for(size_t j=0;j<n;++j){auto value=at(j);if(std::find(out.values.begin(),out.values.end(),value)==out.values.end())out.values.push_back(value);}}
    else{unordered_set<int64_t> seen;seen.reserve(n);for(size_t j=0;j<n;++j){auto value=at(j);if(seen.insert(value).second)out.values.push_back(value);}}
    return true;
}
static bool local_scan(const lvm_local::Scan& s,lvm_local::Cell* r,lvm_local::Cell& result){
    using K=lvm_local::Kind;using B=lvm_local::Bin;using C=lvm_local::Cell;
    auto& counter=r[s.counter];auto& bound=r[s.limit];auto& left=r[s.left];auto& right=r[s.right];
    C step;step.put_int(s.step);
#if defined(__GNUC__) || defined(__clang__)
    if(counter.kind==K::Int&&bound.kind==K::Int&&left.kind==K::Int&&right.kind==K::Int){
        int64_t i=counter.integer,limit=bound.integer,l=left.integer,q=right.integer;
        bool up=s.condition==B::Lt||s.condition==B::Le,inclusive=s.condition==B::Le||s.condition==B::Ge;
        while(up?(inclusive?i<=limit:i<limit):(inclusive?i>=limit:i>limit)){
            int64_t a=s.left==s.counter?i:l,b=s.right==s.counter?i:q;
            bool match=false;
            if(s.modulo){
                if(!b){counter.put_int(i);goto slow;}
                bool zero=(a==INT64_MIN&&b==-1)||a%b==0;match=zero==(s.predicate==B::Eq);
            }else switch(s.predicate){case B::Eq:match=a==b;break;case B::Ne:match=a!=b;break;
                case B::Lt:match=a<b;break;case B::Le:match=a<=b;break;case B::Gt:match=a>b;break;case B::Ge:match=a>=b;break;default:break;}
            if(match){counter.put_int(i);result=r[s.result];return true;}
            int64_t next;if(__builtin_add_overflow(i,s.step,&next)){counter.put_int(i);local_binary(counter,B::Add,counter,step);goto slow;}i=next;
        }
        counter.put_int(i);return false;
    }
#endif
slow:
    while(local_compare(s.condition,counter,bound)){
        bool match;
        if(s.modulo){C mod,zero;zero.put_int(0);local_binary(mod,B::Mod,left,right);match=local_compare(s.predicate,mod,zero);}
        else match=local_compare(s.predicate,left,right);
        if(match){result=r[s.result];return true;}local_binary(counter,B::Add,counter,step);
    }return false;
}
template<class C> static int64_t local_order_statistic(C& values,size_t rank){
    const size_t n=values.size();
    if(rank==0)return *std::min_element(values.begin(),values.end());
    if(rank+1==n)return *std::max_element(values.begin(),values.end());
    if(rank==1){
        int64_t first=std::min(values[0],values[1]),second=std::max(values[0],values[1]);
        for(size_t j=2;j<n;++j){auto x=values[j];if(x<first){second=first;first=x;}else if(x<second)second=x;}
        return second;
    }
    if(rank+2==n){
        int64_t first=std::max(values[0],values[1]),second=std::min(values[0],values[1]);
        for(size_t j=2;j<n;++j){auto x=values[j];if(x>first){second=first;first=x;}else if(x>second)second=x;}
        return second;
    }
    if(n<=16)std::sort(values.begin(),values.end());
    else std::nth_element(values.begin(),values.begin()+rank,values.end());
    return values[rank];
}
// The local compiler's immutable fusion descriptors are also useful to a
// Typed invocation. This entry executes *only* the packed-int typed collection
// kernels, not the local/Optimized interpreter or generic frame engine.
// Restrict source/parameter/return contracts and check actual lexical callees
// before any work. All unsupported or potentially erroneous cases decline.
bool try_typed_collection_call(const V& f,std::span<const V> args,V& result){
    using T=lvm_local::Type;using K=lvm_local::Kind;using B=lvm_local::Bin;
    if(!vm_enabled||lvm_local_enabled||clvs_external_native||lumino_debug::active()||
       task_control::current||!lvs_gc_enabled||!clvs_hash_enabled()||call_depth>=508||
       args.size()!=1||!args[0]||f->type_id!=LVSId::Function)return false;
    auto source=args[0];
    const CLVSIntBuffer* buffer=nullptr;
    if(source->type_id==LVSId::List){if(auto p=clvs_native_list(source))buffer=&p->native_values;}
    if(source->type_id==LVSId::Tuple){if(auto p=clvs_native_tuple(source))buffer=&p->native_values;}
    if(!buffer&&!clvs_packed_set(source))return false;
    auto source_type=source->k();
    auto compatible=[&](const V& fn){
        const auto& def=*fn->bytecode();
        if(!def.module.empty()||!def.local_code||def.params.size()!=1)return false;
        const auto& param=def.params[0];
        auto type=dtype(param.types);
        return !param.fallback&&!has(param.types,"tmp")&&!has(param.types,"global")&&(type=="any"||type==source_type);
    };
    auto unique=[&](const V& fn){
        if(!compatible(fn))return false;
        const auto& code=*fn->bytecode()->local_code;
        if(!code.direct_unique||code.direct_unique->first!=0||
           (code.direct_unique->second!=T::Any&&code.direct_unique->second!=T::Int)||
           (code.result!=T::List&&code.result!=T::Any))return false;
        // Exact set builtin identity. The compiler's direct_unique descriptor
        // proves this intermediate never escapes and only one call exists.
        return code.sites.size()>=2&&local_lookup(fn->scope(),"set")==local_builtin_set;
    };
    if(!compatible(f))return false;
    const auto& code=*f->bytecode()->local_code;
    if(unique(f)){
        gc_maybe();
        result=check(local_unique_list(source,code.direct_unique->second),f->bytecode()->ret);
        ++vm_loops;++lvm_fast_calls;return true;
    }
    if(!code.rank_pipeline||(code.result!=T::Int&&code.result!=T::Any))return false;
    const auto& plan=*code.rank_pipeline;
    if(plan.input!=0)return false;
    const auto& site=code.sites[plan.call_site];
    auto target=local_lookup(f->scope(),site.name);
    if(!target||target->type_id!=LVSId::Function||!unique(target))return false;
    const auto& child=*target->bytecode()->local_code;
    lvm_local::Cell input; input.put(source);
    lvm_local::NativeTemp temporary;
    if(!local_unique_temp(input,child.direct_unique->second,temporary))return false;
    const auto n=static_cast<int64_t>(temporary.values.size());
    const auto bound=plan.length_bound;
    bool early;
    switch(plan.length_test){case B::Lt:early=n<bound;break;case B::Le:early=n<=bound;break;case B::Gt:early=n>bound;break;case B::Ge:early=n>=bound;break;case B::Eq:early=n==bound;break;case B::Ne:early=n!=bound;break;default:return false;}
    if(early){
        if(code.result!=T::Any&&plan.early_return.kind!=K::Int)return false;
        result=check(plan.early_return.box(),f->bytecode()->ret);
    }else{
        int64_t rank=plan.rank_offset;
        if(plan.rank_from_length){
#if defined(__GNUC__) || defined(__clang__)
            if(__builtin_add_overflow(n,rank,&rank))return false;
#else
            return false;
#endif
        }
        if(rank<0)rank+=n;if(rank<0||rank>=n)return false;
        result=check(integer_small(local_order_statistic(temporary.values,static_cast<size_t>(rank))),f->bytecode()->ret);
    }
    gc_maybe();++vm_loops;lvm_fast_calls+=2;return true;
}
// Integer/boolean leaf calls do not need shared-pointer registers. This
// speculative frame is private: a type mismatch or overflow falls back to
// the existing exact scalar leaf, with no user-visible effects to replay.
static bool local_small_leaf(const lvm_local::Code& code,const lvm_local::Site& site,const lvm_local::Cell* caller,lvm_local::Cell& result,uint64_t& ops){
    using O=lvm_local::Op;using K=lvm_local::Kind;using T=lvm_local::Type;using B=lvm_local::Bin;
    struct Small {int64_t n;K kind;};
    std::array<Small,32> r{};
    auto accepts=[](T t,K k){return k!=K::Unset&&(t==T::Any||(t==T::Int&&k==K::Int)||(t==T::Bool&&k==K::Bool));};
    auto binary=[](B op,Small a,Small b,Small& d){
        if(a.kind==K::Unset||b.kind==K::Unset)return false;
        if(op>=B::Eq&&op<=B::Ge){
            if(a.kind!=b.kind||(a.kind==K::Bool&&op!=B::Eq&&op!=B::Ne))return false;
            d={op==B::Eq?a.n==b.n:op==B::Ne?a.n!=b.n:op==B::Lt?a.n<b.n:op==B::Le?a.n<=b.n:op==B::Gt?a.n>b.n:a.n>=b.n,K::Bool};return true;
        }
        if(a.kind!=K::Int||b.kind!=K::Int)return false;
        using S=lvm::ScalarOp;S scalar;
        switch(op){case B::Add:scalar=S::Add;break;case B::Sub:scalar=S::Sub;break;case B::Mul:scalar=S::Mul;break;
        case B::Mod:scalar=S::Mod;break;case B::FloorDiv:scalar=S::FloorDiv;break;
        case B::BitAnd:scalar=S::BitAnd;break;case B::BitOr:scalar=S::BitOr;break;case B::BitXor:scalar=S::BitXor;break;default:return false;}
        int64_t n;if(!scalar_int(scalar,a.n,b.n,n))return false;d={n,K::Int};return true;
    };
    for(size_t j=0;j<site.args.size();++j){const auto& a=caller[site.args[j]];if((a.kind!=K::Int&&a.kind!=K::Bool)||!accepts(code.types[j],a.kind))return false;r[j]={a.integer,a.kind};}
    size_t pc=0;uint64_t count=0;
    while(pc<code.ins.size()){
        const auto& i=code.ins[pc++];++count;
        switch(i.op){
        case O::Const:{const auto& c=code.constants[i.a];if(c.kind!=K::Int&&c.kind!=K::Bool)return false;r[i.d]={c.integer,c.kind};break;}
        case O::Move:if(!accepts(code.types[i.d],r[i.a].kind))return false;r[i.d]=r[i.a];break;
        case O::Binary:{Small v;if(!binary(i.binary,r[i.a],r[i.b],v)||(i.c&&!accepts(code.types[i.d],v.kind)))return false;r[i.d]=v;break;}
        case O::Not:if(r[i.a].kind==K::Unset)return false;r[i.d]={!r[i.a].n,K::Bool};break;
        case O::Neg:if(r[i.a].kind!=K::Int||r[i.a].n==INT64_MIN)return false;r[i.d]={-r[i.a].n,K::Int};break;
        case O::Jump:pc=i.jump;break;
        case O::JumpFalse:case O::JumpTrue:if(r[i.a].kind==K::Unset)return false;if((r[i.a].n!=0)==(i.op==O::JumpTrue))pc=i.jump;break;
        case O::BranchCompare:{Small v;if(!binary(i.binary,r[i.a],r[i.b],v))return false;if(!v.n)pc=i.jump;break;}
        case O::BranchModZero:{auto a=r[i.a],b=r[i.b];if(a.kind!=K::Int||b.kind!=K::Int||!b.n||(a.n==INT64_MIN&&b.n==-1))return false;if((a.n%b.n==0)!=(i.binary==B::Eq))pc=i.jump;break;}
        case O::Return:{auto v=r[i.d];if(!accepts(code.result,v.kind))return false;if(v.kind==K::Int)result.put_int(v.n);else result.put_bool(v.n!=0);ops+=count;return true;}
        case O::Nop:break;
        default:return false;
        }
    }
    return false;
}
// A guarded, acyclic primitive-only callee consumes the parent registers
// directly. It shares the normal arithmetic and type checks, including BigInt.
lvm_local::Cell local_scalar_leaf(const lvm_local::Code& code,const lvm_local::Site& site,const lvm_local::Cell* caller){
    using O=lvm_local::Op;using K=lvm_local::Kind;using B=lvm_local::Bin;using C=lvm_local::Cell;
    C fast;uint64_t ops=0;
    if(code.result!=lvm_local::Type::Float&&local_small_leaf(code,site,caller,fast,ops)){lvm_local_ops+=ops;return fast;}
    boost::container::small_vector<C,32> r;r.resize(code.types.size());size_t pc=0;
    try{
        for(size_t j=0;j<site.args.size();++j)r[j].coerce(caller[site.args[j]],code.types[j]);
        while(pc<code.ins.size()){
            const auto& i=code.ins[pc++];++ops;
            switch(i.op){
            case O::Const:r[i.d]=code.constants[i.a];break;
            case O::Move:r[i.d].coerce(r[i.a],code.types[i.d]);break;
            case O::Binary:if(i.c){C tmp;local_binary(tmp,i.binary,r[i.a],r[i.b]);r[i.d].coerce(tmp,code.types[i.d]);}else local_binary(r[i.d],i.binary,r[i.a],r[i.b]);break;
            case O::Not:r[i.d].put_bool(!r[i.a].truthy());break;
            case O::Neg:{if(r[i.a].kind==K::Float){r[i.d].put_float(-r[i.a].real);break;}C zero;zero.put_int(0);local_binary(r[i.d],B::Sub,zero,r[i.a]);break;}
            case O::Jump:pc=i.jump;break;
            case O::JumpFalse:if(!r[i.a].truthy())pc=i.jump;break;
            case O::JumpTrue:if(r[i.a].truthy())pc=i.jump;break;
            case O::BranchCompare:if(!local_compare(i.binary,r[i.a],r[i.b]))pc=i.jump;break;
            case O::BranchModZero:{auto& x=r[i.a];auto& y=r[i.b];bool zero;
                if(x.kind==K::Int&&y.kind==K::Int&&y.integer&&(x.integer!=INT64_MIN||y.integer!=-1))zero=x.integer%y.integer==0;
                else{C mod,z;z.put_int(0);local_binary(mod,B::Mod,x,y);zero=local_compare(B::Eq,mod,z);}
                if(zero!=(i.binary==B::Eq))pc=i.jump;break;}
            case O::Return:{C result;result.coerce(r[i.d],code.result);lvm_local_ops+=ops;return result;}
            case O::Nop:break;
            default:throw Error("invalid scalar leaf instruction");
            }
        }
        throw Error("invalid scalar leaf");
    }catch(const LocatedError&){throw;}catch(const Error& e){
        int at=0;if(!code.ins.empty()){size_t j=pc?min(pc-1,code.ins.size()-1):0;for(;;){if(code.ins[j].line){at=code.ins[j].line;break;}if(!j)break;--j;}}
        throw LocatedError(e.what(),at?at:line);
    }
}
V execute_local(const V& f,std::span<const V> args){
    using O=lvm_local::Op;using K=lvm_local::Kind;using B=lvm_local::Bin;using T=lvm_local::Type;using C=lvm_local::Cell;
    const auto& code=*f->bytecode()->local_code;
    size_t pc=0;try{
    gc_maybe();
    if(code.direct_unique){
        auto [src,item_type]=*code.direct_unique;
        // All parameter contracts are still checked, even if some parameters
        // are unused on this fused path.
        for(size_t j=0;j<args.size();++j){C incoming,checked;incoming.put(args[j]);checked.coerce(incoming,code.types[j]);}
        auto out=local_unique_list(args[src],item_type);++vm_loops;lvm_local_ops+=2;return out;
    }
    if(code.rank_pipeline&&clvs_hash_enabled()){
        const auto& plan=*code.rank_pipeline;const auto& site=code.sites[plan.call_site];
        auto target=f->scope()->get(site.name);
        if(target->type_id==LVSId::Function&&target->bytecode()->local_code){
            const auto& child=*target->bytecode()->local_code;
            if(child.direct_unique&&child.arity==1&&child.direct_unique->first==0){
                for(size_t j=0;j<args.size();++j){C incoming,checked;incoming.put(args[j]);checked.coerce(incoming,code.types[j]);}
                C source,checked;source.put(args[plan.input]);checked.coerce(source,child.types[0]);
                lvm_local::NativeTemp temp;
                if(local_unique_temp(checked,child.direct_unique->second,temp)){
                    {DepthGuard child_guard(call_depth,512,"Recursion limit exceeded");DepthGuard builtin_guard(call_depth,512,"Recursion limit exceeded");}
                    ++lvm_local_calls;++lvm_fast_calls;++vm_loops;lvm_local_ops+=2;
                    C size,limit;size.put_int(static_cast<int64_t>(temp.values.size()));limit.put_int(plan.length_bound);
                    {DepthGuard len_guard(call_depth,512,"Recursion limit exceeded");}
                    C result;
                    if(local_compare(plan.length_test,size,limit)){
                        result.coerce(plan.early_return,code.result);lvm_local_ops+=3;return result.box();
                    }
                    {DepthGuard sort_guard(call_depth,512,"Recursion limit exceeded");}
                    int64_t rank=plan.rank_offset;
                    if(plan.rank_from_length){
                        DepthGuard len_guard(call_depth,512,"Recursion limit exceeded");
#if defined(__GNUC__) || defined(__clang__)
                        if(__builtin_add_overflow(size.integer,rank,&rank))throw Error("integer too large for index");
#else
                        cpp_int wide=cpp_int(size.integer)+rank;if(wide<INT64_MIN||wide>INT64_MAX)throw Error("integer too large for index");rank=wide.convert_to<int64_t>();
#endif
                    }
                    if(rank<0)rank+=size.integer;
                    if(rank<0||static_cast<uint64_t>(rank)>=temp.values.size())throw Error("IndexError: index out of bounds");
                    C value;value.put_int(local_order_statistic(temp.values,static_cast<size_t>(rank)));result.coerce(value,code.result);lvm_local_ops+=5;return result.box();
                }
            }
        }
    }
    boost::container::small_vector<C,24> r;r.resize(code.types.size());
    // Each acyclic call site executes at most once in this frame, so two
    // stable inline temp owners suffice; other sites materialize normally.
    optional<std::array<lvm_local::NativeTemp,2>> temporaries;size_t temporary_count=0;
    for(size_t j=0;j<args.size();++j){C v;v.put(args[j]);r[j].coerce(v,code.types[j]);}
    auto scope=f->scope();
    // In a frame containing only capture-free scalar calls and no member
    // calls, no instruction can rebind a lexical callee. Resolve
    // those call targets once per invocation (never across invocations).
    boost::container::small_vector<const lvm_local::Code*,8> leaf_targets;
    if(!code.sites.empty()&&code.sites.size()<=64){
        leaf_targets.resize(code.sites.size(),nullptr);bool safe=true,found=false;
        for(const auto& in:code.ins){
            if(in.op==O::Call){
                const auto& site=code.sites[in.a];auto target=local_lookup(scope,site.name);
                if(!target||target->type_id!=LVSId::Function||!target->bytecode()->local_code||
                   !target->bytecode()->local_code->scalar_leaf||target->bytecode()->params.size()!=site.args.size()){safe=false;break;}
                leaf_targets[in.a]=target->bytecode()->local_code.get();found=true;
            }else if(in.op==O::Member){safe=false;break;}
        }
        if(!safe||!found)leaf_targets.clear();
    }
    // Count register ops locally rather than a global increment per dispatch.
    uint64_t ops=0,local_loops=0,native_loops=0;
    while(pc<code.ins.size()){
        const auto& i=code.ins[pc++];++ops;
        switch(i.op){
        case O::Const:r[i.d]=code.constants[i.a];break;
        case O::External:{auto v=scope->get(code.externals[i.a]);r[i.d].put(std::move(v));break;}
        case O::Move:r[i.d].coerce(r[i.a],code.types[i.d]);break;
        case O::Binary:
            if(i.c){C tmp;local_binary(tmp,i.binary,r[i.a],r[i.b]);r[i.d].coerce(tmp,code.types[i.d]);}
            else local_binary(r[i.d],i.binary,r[i.a],r[i.b]);break;
        case O::Not:r[i.d].put_bool(!r[i.a].truthy());break;
        case O::Neg:{if(r[i.a].kind==K::Float){r[i.d].put_float(-r[i.a].real);break;}C zero;zero.put_int(0);local_binary(r[i.d],B::Sub,zero,r[i.a]);break;}
        case O::Jump:if(i.jump<pc&&lvs_gc_debt>=lvs_gc_threshold)gc_maybe();pc=i.jump;break;
        case O::JumpFalse:if(!r[i.a].truthy())pc=i.jump;break;
        case O::JumpTrue:if(r[i.a].truthy())pc=i.jump;break;
        case O::BranchCompare:if(!local_compare(i.binary,r[i.a],r[i.b]))pc=i.jump;break;
        case O::BranchStringSet:{
            const auto& value=r[i.a];const auto checked=value.kind==K::Object&&value.object->type_id==LVSId::String?value.object:check(value.box(),"string");const auto& str=checked->sread();const auto& table=code.char_tables[i.b];
            bool match=str.size()==1?table.ascii[static_cast<unsigned char>(str[0])]!=0:std::find(table.multi.begin(),table.multi.end(),str)!=table.multi.end();
            if(!match)pc=i.jump;break;
        }
        case O::BranchModZero:{
            auto& x=r[i.a];auto& y=r[i.b];bool zero;
            if(x.kind==K::Int&&y.kind==K::Int&&y.integer&&(x.integer!=INT64_MIN||y.integer!=-1))zero=x.integer%y.integer==0;
            else{C mod,z;z.put_int(0);local_binary(mod,B::Mod,x,y);zero=local_compare(B::Eq,mod,z);}
            if(zero!=(i.binary==B::Eq))pc=i.jump;break;}
        case O::List:{
            auto& site=code.sites[i.a];
            if(clvs_hash_enabled()&&all_of(site.args.begin(),site.args.end(),[&](auto j){return r[j].kind==K::Int;})){
                vector<int64_t> values;values.reserve(site.args.size());for(auto j:site.args)values.push_back(r[j].integer);
                r[i.d].put(gc_make<LVSCompactIntList>(std::move(values)));break;
            }
            A values;values.reserve(site.args.size());for(auto j:site.args)values.push_back(r[j].box());
            r[i.d].put(clvs_runtime_sequence(std::move(values),"lst"));break;}
        case O::Dict:{
            auto& site=code.sites[i.a];auto dst=val("dct");
            for(size_t j=0;j<site.args.size();j+=2){
                auto& key=r[site.args[j]];auto& value=r[site.args[j+1]];
                if(key.kind==K::Int&&value.kind==K::Int){if(auto table=clvs_packed_dict(dst)){table->put(key.integer,value.integer);continue;}}
                dictput(dst,key.box(),value.box());
            }
            r[i.d].put(std::move(dst));break;}
        case O::SetIndex:{
            auto& base=r[i.a];auto& key=r[i.b];auto& value=r[i.d];auto obj=base.box();
            if(key.kind==K::Int&&value.kind==K::Int&&clvs_hash_enabled()){
                if(obj->type_id==LVSId::List)if(auto p=clvs_native_list(obj)){
                    auto typed=dynamic_cast<const LVSTypedList*>(obj.get());
                    if(!typed||typed->element_type=="int"||typed->element_type=="any"){
                        auto k=key.integer;auto n=p->native_values.size();
                        if(k<0){if(n>static_cast<size_t>(INT64_MAX))throw Error("IndexError: index out of bounds");k+=static_cast<int64_t>(n);}
                        if(k<0||static_cast<uint64_t>(k)>=n)throw Error("IndexError: index out of bounds");
                        p->native_values.set(static_cast<size_t>(k),value.integer);break;
                    }
                }
                if(obj->type_id==LVSId::Dict){clvs_dict_put_small(obj,key.integer,value.box());break;}
            }
            set_index(obj,key.box(),value.box());break;}
        case O::Index:{
            auto& base=r[i.a];auto& key=r[i.b];
            if(base.kind==K::NativeList&&!base.temporary->materialized&&key.kind==K::Int){
                auto k=key.integer;const auto& v=base.temporary->values;auto n=v.size();if(k<0)k+=static_cast<int64_t>(n);
                if(k<0||static_cast<uint64_t>(k)>=n)throw Error("IndexError: index out of bounds");
                r[i.d].put_int(v[static_cast<size_t>(k)]);break;
            }
            if(clvs_hash_enabled()&&base.kind==K::Object&&key.kind==K::Int){
                if(base.object->type_id==LVSId::Dict){
                    if(auto table=clvs_packed_dict(base.object)){int64_t value;if(!table->get(key.integer,value))throw Error("KeyError: "+to_string(key.integer));r[i.d].put_int(value);break;}
                    if(!clvs_frozen_flat(base.object)){auto pos=clvs_dict_find_small(base.object,key.integer);if(pos==clvs_missing)throw Error("KeyError: "+to_string(key.integer));r[i.d].put(clvs_dict_entries(base.object)[pos].second);break;}
                }
                const CLVSIntBuffer* buffer=nullptr;
                if(base.object->type_id==LVSId::List){if(auto p=clvs_native_list(base.object))buffer=&p->native_values;}
                if(base.object->type_id==LVSId::Tuple){if(auto p=clvs_native_tuple(base.object))buffer=&p->native_values;}
                if(buffer){auto k=key.integer;auto n=buffer->size();
                    if(k<0){if(n>static_cast<size_t>(INT64_MAX))throw Error("IndexError: index out of bounds");k+=static_cast<int64_t>(n);}
                    if(k<0||static_cast<uint64_t>(k)>=n)throw Error("IndexError: index out of bounds");
                    r[i.d].put_int(buffer->get(static_cast<size_t>(k)));break;}
            }
            r[i.d].put(indexv(base.box(),key.box()));break;}
        case O::Call:{
            const auto& site=code.sites[i.a];
            if(!leaf_targets.empty()&&leaf_targets[i.a]){
                DepthGuard guard(call_depth,512,"Recursion limit exceeded");++lvm_local_calls;++lvm_fast_calls;
                adaptive_profile::Trace trace(site.name);
                r[i.d]=local_scalar_leaf(*leaf_targets[i.a],site,r.data());break;
            }
            auto target=scope->get(site.name);
            if(target->type_id==LVSId::Function&&target->bytecode()->local_code&&target->bytecode()->params.size()==site.args.size()){
                const auto& child=*target->bytecode()->local_code;
                if(child.scalar_leaf){DepthGuard guard(call_depth,512,"Recursion limit exceeded");++lvm_local_calls;++lvm_fast_calls;adaptive_profile::Trace trace(target->bytecode()->name);r[i.d]=local_scalar_leaf(child,site,r.data());break;}
                if(code.acyclic&&temporary_count<2&&child.direct_unique){
                    auto [src,item_type]=*child.direct_unique;
                    // The call graph guard established the real set builtin.
                    // Check each argument contract before using the detached
                    // native result and preserve both call depth limits.
                    for(size_t j=0;j<site.args.size();++j){C checked;checked.coerce(r[site.args[j]],child.types[j]);}
                    if(!temporaries)temporaries.emplace();
                    auto& temp=(*temporaries)[temporary_count];
                    if(local_unique_temp(r[site.args[src]],item_type,temp)){
                        DepthGuard function_guard(call_depth,512,"Recursion limit exceeded");
                        DepthGuard builtin_guard(call_depth,512,"Recursion limit exceeded");
                        ++lvm_local_calls;++lvm_fast_calls;++vm_loops;lvm_local_ops+=2;
                        ++temporary_count;r[i.d].put_native(&temp);break;
                    }
                }
                boost::container::small_vector<V,8> values;for(auto j:site.args)values.push_back(r[j].box());
                DepthGuard guard(call_depth,512,"Recursion limit exceeded");++lvm_local_calls;++lvm_fast_calls;
                diagnostics_stack::Frame frame(target->bytecode()->name,line);
                adaptive_profile::Trace trace(target->bytecode()->name);
                r[i.d].put(execute_local(target,std::span<const V>(values.data(),values.size())));
            }else{A values;values.reserve(site.args.size());for(auto j:site.args)values.push_back(r[j].box());r[i.d].put(call(std::move(target),std::move(values)));}break;}
        case O::Member:{
            const auto& site=code.sites[i.a];auto& receiver=r[i.b];
            if(receiver.kind==K::NativeList&&!receiver.temporary->materialized){
                auto& v=receiver.temporary->values;
                if(site.name=="len"&&site.args.empty()){DepthGuard guard(call_depth,512,"Recursion limit exceeded");r[i.d].put_int(static_cast<int64_t>(v.size()));break;}
                if(site.name=="sort"&&site.args.empty()){DepthGuard guard(call_depth,512,"Recursion limit exceeded");std::sort(v.begin(),v.end());r[i.d].put_void();break;}
                if(site.name=="reverse"&&site.args.empty()){DepthGuard guard(call_depth,512,"Recursion limit exceeded");std::reverse(v.begin(),v.end());r[i.d].put_void();break;}
                if(site.name=="append"&&site.args.size()==1&&r[site.args[0]].kind==K::Int){v.push_back(r[site.args[0]].integer);r[i.d].put_void();break;}
                if(site.name=="pop"&&site.args.empty()){DepthGuard guard(call_depth,512,"Recursion limit exceeded");if(v.empty())throw Error("IndexError: index out of bounds");auto x=v.back();v.pop_back();r[i.d].put_int(x);break;}
            }
            auto obj=receiver.box();
            if(site.name=="len"&&site.args.empty()&&(obj->type_id==LVSId::List||obj->type_id==LVSId::Tuple||obj->type_id==LVSId::Set||obj->type_id==LVSId::Dict||obj->type_id==LVSId::Bytes)){
                DepthGuard guard(call_depth,512,"Recursion limit exceeded");auto n=clvs_collection_size(obj);if(n<=static_cast<size_t>(INT64_MAX))r[i.d].put_int(static_cast<int64_t>(n));else r[i.d].put(integer(n));break;
            }
            if(site.name=="len"&&site.args.empty()&&obj->type_id==LVSId::String){DepthGuard guard(call_depth,512,"Recursion limit exceeded");auto n=clvs_string_length(obj);if(n<=static_cast<size_t>(INT64_MAX))r[i.d].put_int(static_cast<int64_t>(n));else r[i.d].put(integer(n));break;}
            if(site.name=="sort"&&site.args.empty()&&obj->type_id==LVSId::List){
                DepthGuard guard(call_depth,512,"Recursion limit exceeded");
                clvs_sequence_sort(obj);r[i.d].put_void();break;
            }
            if(site.name=="pop"&&site.args.empty()&&obj->type_id==LVSId::List){
                task_control::poll();DepthGuard guard(call_depth,512,"Recursion limit exceeded");
                if(clvs_hash_enabled())if(auto p=clvs_native_list(obj)){
                    r[i.d].put_int(p->native_values.pop_back());break;
                }
                r[i.d].put(clvs_boxed_pop(obj));break;
            }
            if(site.name=="append"&&site.args.size()==1&&obj->type_id==LVSId::List){
                auto& arg=r[site.args[0]];
                if(clvs_hash_enabled()&&arg.kind==K::Int)if(auto p=clvs_native_list(obj)){
                    auto typed=dynamic_cast<const LVSTypedList*>(obj.get());
                    if(!typed||typed->element_type=="int"||typed->element_type=="any"){p->native_values.push_back(arg.integer);r[i.d].put_void();break;}
                }
                clvs_list_append(obj,arg.box());r[i.d].put_void();break;
            }
            if(site.name=="isqrt"&&!site.math_receiver.empty()&&site.args.size()==1){
                const auto& a=r[site.args[0]];
                if(a.kind==K::Int&&a.integer>=0){
                    DepthGuard guard(call_depth,512,"Recursion limit exceeded");
                    uint64_t x=static_cast<uint64_t>(a.integer);uint64_t q=static_cast<uint64_t>(std::sqrt(static_cast<double>(x)));
                    while(q&&q>x/q)--q;while(q+1<=x/(q+1))++q;r[i.d].put_int(static_cast<int64_t>(q));break;
                }
            }
            A values;values.reserve(site.args.size());for(auto j:site.args)values.push_back(r[j].box());
            r[i.d].put(call(member(obj,site.name),std::move(values)));break;}
        case O::EachCollectionStart:{
            // Ordinary foreach captures a shallow snapshot, not a live iterator.
            auto source=r[i.a].box();V snap;
            if(source->type_id==LVSId::List&&clvs_hash_enabled()&&clvs_native_list(source))snap=source->clone();
            else snap=clvs_runtime_sequence(iterable(source),"lst");
            r[i.d].put(std::move(snap));r[i.b].put_int(0);break;}
        case O::EachCollectionNext:{
            auto& snap=r[i.a].object;auto n=clvs_collection_size(snap);auto j=static_cast<size_t>(r[i.b].integer);
            if(j>=n){pc=i.jump;break;}
            C value;
            if(clvs_hash_enabled())if(auto p=clvs_native_list(snap))value.put_int(p->native_values.get(j));
            if(value.kind==K::Unset)value.put(indexv(snap,integer(j)));
            r[i.d].coerce(value,code.types[i.d]);r[i.b].put_int(static_cast<int64_t>(j+1));break;}
        case O::EachStart:r[i.d].put(check(r[i.a].box(),"string"));r[i.b].put_int(0);break;
        case O::EachNext:{
            const auto& text_value=r[i.a].object->sread();auto start=static_cast<size_t>(r[i.b].integer);
            if(start>=text_value.size()){pc=i.jump;break;}
            auto end=start+1;while(end<text_value.size()&&(static_cast<unsigned char>(text_value[end])&0xc0)==0x80)++end;
            const auto byte=static_cast<unsigned char>(text_value[start]);
            if(end==start+1&&byte<128){auto& cached=generic_ascii_chars[byte];if(!cached)cached=text(string(1,char(byte)));r[i.d].put(cached);}
            else r[i.d].put(text(text_value.substr(start,end-start)));
            r[i.b].put_int(static_cast<int64_t>(end));break;
        }
        case O::AppendEach:local_append_each(r[i.a].box(),r[i.d].box(),static_cast<T>(i.b));++local_loops;break;
        case O::CountEach:{
            auto count=local_count_each(r[i.a].box(),r[i.b].box(),i.binary==B::In);
            C delta;delta.put(integer(count));local_binary(r[i.d],B::Add,r[i.d],delta);++local_loops;break;}
        case O::LiteralCount:{
            const auto& table=code.char_tables[i.b];auto owner=r[i.a].box();const auto& input=owner->sread();
            // The input is a guarded string local. Every group is visited.
            size_t count=0;bool positive=i.binary==B::In;
            for(size_t j=0;j<input.size();){size_t k=j+1;
                while(k<input.size()&&(static_cast<unsigned char>(input[k])&0xc0)==0x80)++k;
                bool found=k==j+1?table.ascii[static_cast<unsigned char>(input[j])]!=0:
                    (!table.multi.empty()&&std::find(table.multi.begin(),table.multi.end(),std::string_view(input).substr(j,k-j))!=table.multi.end());
                count+=found==positive;j=k;
            }
            C delta;delta.put(integer(count));local_binary(r[i.d],B::Add,r[i.d],delta);++local_loops;break;}
        case O::WeightedCount:{
            const auto& table=code.weighted_chars[i.b];auto owner=r[i.a].box();const auto& input=owner->sread();
            auto& total=r[i.d];bool small=total.kind==K::Int;int64_t acc=total.integer;
            for(size_t j=0;j<input.size();){
                size_t k=j+1;while(k<input.size()&&(static_cast<unsigned char>(input[k])&0xc0)==0x80)++k;
                auto step=table.other;
                if(k==j+1)step=table.ascii[static_cast<unsigned char>(input[j])];
                else{auto key=std::string_view(input).substr(j,k-j);for(const auto& item:table.multi)if(item.first==key){step=item.second;break;}}
                // A zero default means no update on unmatched characters.
                if(step){
#if defined(__GNUC__) || defined(__clang__)
                    if(small){int64_t next;if(!__builtin_add_overflow(acc,step,&next)){acc=next;j=k;continue;}total.put_int(acc);small=false;}
#endif
                    C delta;delta.put_int(step);local_binary(total,B::Add,total,delta);
                }
                j=k;
            }
#if defined(__GNUC__) || defined(__clang__)
            if(small)total.put_int(acc);
#endif
            ++local_loops;++native_loops;break;}
        case O::Stride:local_stride(code.strides[i.d],r.data());++local_loops;++native_loops;break;
        case O::LoopStart:++local_loops;break;
        case O::Nop:break;
        case O::UniqueList:r[i.d].put(local_unique_list(r[i.a].box(),static_cast<T>(i.b)));++local_loops;break;
        case O::ScanReturn:{
            C value;++local_loops;++native_loops;
            if(local_scan(code.scans[i.d],r.data(),value)){
                lvm_local_ops+=ops;vm_loops+=local_loops;lvm_tight_loops+=native_loops;
                C result;result.coerce(value,code.result);return result.box();
            }break;}
        case O::Return:{
            lvm_local_ops+=ops;vm_loops+=local_loops;lvm_tight_loops+=native_loops;C result;result.coerce(r[i.d],code.result);return result.box();}
        }
    }
    lvm_local_ops+=ops;throw Error("invalid local register program");
    }catch(const LocatedError&){throw;}catch(const Error& e){
        int at=0;if(!code.ins.empty()){
            size_t j=pc?min(pc-1,code.ins.size()-1):0;
            for(;;){if(code.ins[j].line){at=code.ins[j].line;break;}if(!j)break;--j;}
        }
        throw LocatedError(e.what(),at?at:line);
    }
}

// Fuse a counted bytecode loop whose only statement is a guarded call and
// assignment. Each function invocation still runs and produces a fresh
// result. This hoists interpreter dispatch and call-graph guards, NOT work.
bool try_local_call_loop(const lvm::Instruction& inst,const S& scope){
    using O=lvm::Op;using B=lvm::ScalarOp;
    if(inst.blocks.size()!=4)return false;
    const auto& init=inst.blocks[0]->ins;const auto& test=inst.blocks[1]->ins;
    const auto& update=inst.blocks[2]->ins;const auto& body=inst.blocks[3]->ins;
    if(init.size()!=2||init[1].op!=O::Declare||init[1].names!=vector<string>{"int"}||
       test.size()!=3||test[0].op!=O::Load||test[0].t!=init[1].t||test[2].op!=O::Binary||
       update.size()!=2||update[0].op!=O::Const||update[1].op!=O::CompoundName||update[1].t!=init[1].t||
       body.size()<2||body.back().op!=O::Store||body[body.size()-2].op!=O::CallNamedDirect)return false;
    const auto cond=test[2].scalar;
    if(cond!=B::Lt&&cond!=B::Le&&cond!=B::Gt&&cond!=B::Ge)return false;
    const auto& iterator=init[1].t;const auto& destination=body.back().t;const auto& callsite=body[body.size()-2];
    if(destination==iterator||callsite.t==iterator||callsite.t==destination||callsite.count!=body.size()-2||callsite.count>16)return false;
    auto binding=[&](const string& name)->Binding*{
        for(auto p=scope;p;p=p->parent()){
            auto it=p->data.find(name);if(it!=p->data.end())return &it->second;
            if(p->resolver)return nullptr;
        }return nullptr;
    };
    auto scalar=[&](const lvm::Instruction& i,int64_t& value)->bool{
        V x;if(i.op==O::Const)x=i.constant;else if(i.op==O::Load){auto b=binding(i.t);if(!b)return false;x=b->v;}else return false;
        if(!x||x->type_id!=LVSId::SmallInt)return false;value=x->small_value();return true;
    };
    int64_t index,limit,step;
    if(!scalar(init[0],index)||!scalar(test[1],limit)||!scalar(update[0],step))return false;
    if(test[1].op==O::Load&&(test[1].t==destination||test[1].t==iterator))return false;
    if(update[1].u=="-"){if(step==INT64_MIN)return false;step=-step;}
    else if(update[1].u!="+")return false;
    bool ascending=cond==B::Lt||cond==B::Le,inclusive=cond==B::Le||cond==B::Ge;
    if((ascending&&step<=0)||(!ascending&&step>=0))return false;
    if((ascending&&limit>INT64_MAX-step)||(!ascending&&limit<INT64_MIN-step))return false;
    auto more=[&]{return ascending?(inclusive?index<=limit:index<limit):(inclusive?index>=limit:index>limit);};
    if(!more())return true; // as in an empty for: never resolve its body.
    auto dst=binding(destination),callee=binding(callsite.t);
    if(!dst||dst->constant||!callee||!callee->v||callee->v->type_id!=LVSId::Function)return false;
    auto f=callee->v;if(!f->bytecode()->local_code||f->bytecode()->params.size()!=callsite.count)return false;
    boost::container::small_vector<const Value*,16> seen;if(!local_guard(f,seen))return false;
    // The destination is assigned between calls. Do not hoist a guard if
    // that assignment could rebind any captured external/callee/module
    // used anywhere in the guarded call graph (including the set builtin).
    for(auto raw:seen){
        const auto& dep=*const_cast<Value*>(raw)->bytecode()->local_code;
        if(std::find(dep.externals.begin(),dep.externals.end(),destination)!=dep.externals.end())return false;
        for(const auto& site:dep.sites)if((!site.member&&site.name==destination)||site.math_receiver==destination)return false;
    }
    enum class Arg:uint8_t{Fixed,Counter,Destination};
    std::array<Arg,16> kind{};std::array<V,16> args{};
    for(size_t j=0;j<callsite.count;++j){
        const auto& arg=body[j];
        if(arg.op==O::Const){args[j]=arg.constant;kind[j]=Arg::Fixed;}
        else if(arg.op==O::Load){
            if(arg.t==iterator)kind[j]=Arg::Counter;
            else if(arg.t==destination){if(!dst->v||dst->v->type_id==LVSId::Unset)return false;kind[j]=Arg::Destination;}
            else{auto value=binding(arg.t);if(!value||!value->v||value->v->type_id==LVSId::Unset)return false;args[j]=value->v;kind[j]=Arg::Fixed;}
        }else return false;
    }
    if(all_of(kind.begin(),kind.begin()+callsite.count,[](Arg a){return a==Arg::Fixed;})&&
       prefer_typed_numeric_loop(f,std::span<const V>(args.data(),callsite.count)))return false;
    DepthGuard guard(call_depth,512,"Recursion limit exceeded");
    // Pure, fixed-argument collection pipelines can reuse scratch storage
    // across iterations. Every iteration recomputes uniqueness and sorting;
    // no result, input-derived table, or selected rank is memoized.
    if(all_of(kind.begin(),kind.begin()+callsite.count,[](Arg a){return a==Arg::Fixed;})&&call_depth<=510){
        using C=lvm_local::Cell;using K=lvm_local::Kind;using T=lvm_local::Type;using Bn=lvm_local::Bin;
        const auto& program=*f->bytecode()->local_code;
        const lvm_local::RankPipeline* rank=program.rank_pipeline?&*program.rank_pipeline:nullptr;
        bool direct=program.direct_unique.has_value()&&!rank;
        const lvm_local::Code* unique_code=direct?&program:nullptr;
        uint16_t src_index=direct?program.direct_unique->first:0;
        if(rank){
            const auto& site=program.sites[rank->call_site];auto target=local_lookup(f->scope(),site.name);
            if(target&&target->type_id==LVSId::Function&&target->bytecode()->local_code){
                const auto& inner=*target->bytecode()->local_code;
                if(inner.direct_unique&&inner.arity==1&&inner.direct_unique->first==0){unique_code=&inner;src_index=rank->input;}
            }
        }
        if(unique_code&&src_index<callsite.count&&(unique_code->direct_unique->second==T::Int||unique_code->direct_unique->second==T::Any)&&
           (!direct||((dst->type=="any"||dst->type=="lst")&&(program.result==T::Any||program.result==T::List)))){
            // Validate invariant parameter types before any invocation.
            for(size_t j=0;j<callsite.count;++j){C incoming,checked;incoming.put(args[j]);checked.coerce(incoming,program.types[j]);}
            C source,checked;source.put(args[src_index]);checked.coerce(source,unique_code->types[unique_code->direct_unique->first]);
            V source_object=checked.box();
            const CLVSIntBuffer* buffer=nullptr;
            if(clvs_hash_enabled()){
                if(source_object->type_id==LVSId::List){if(auto p=clvs_native_list(source_object))buffer=&p->native_values;}
                if(source_object->type_id==LVSId::Tuple){if(auto p=clvs_native_tuple(source_object))buffer=&p->native_values;}
            }
            if(buffer){
                boost::container::small_vector<int64_t,32> scratch;scratch.reserve(buffer->size());
                unordered_set<int64_t> seen;if(buffer->size()>32)seen.reserve(buffer->size());
                gc_maybe();
                while(more()){
                    scratch.clear();
                    if(buffer->size()<=32){
                        for(size_t j=0;j<buffer->size();++j){auto value=buffer->get(j);if(std::find(scratch.begin(),scratch.end(),value)==scratch.end())scratch.push_back(value);}
                    }else{
                        seen.clear();for(size_t j=0;j<buffer->size();++j){auto value=buffer->get(j);if(seen.insert(value).second)scratch.push_back(value);}
                    }
                    ++lvm_local_calls;++lvm_fast_calls;++vm_loops;lvm_local_ops+=2;
                    if(direct){
                        // Unobservable old output storage may be recycled,
                        // exactly like a uniquely-owned scalar update. A live
                        // alias or shared backing always forces a new list.
                        bool reused=false;
                        if(dst->v&&dst->v.use_count()==1&&dst->v->type_id==LVSId::List&&!dynamic_cast<LVSTypedList*>(dst->v.get())){
                            if(auto packed=clvs_native_list(dst->v);packed&&packed->native_values.data.use_count()==1){
                                auto& data=*packed->native_values.data;
                                if(auto narrow=std::get_if<CLVSIntBuffer::Narrow>(&data);narrow&&
                                   all_of(scratch.begin(),scratch.end(),CLVSIntBuffer::fits)&&narrow->capacity()<=max<size_t>(64,scratch.size()*4)){
                                    narrow->reserve(scratch.size());narrow->resize(scratch.size());
                                    for(size_t j=0;j<scratch.size();++j)(*narrow)[j]=static_cast<int32_t>(scratch[j]);reused=true;
                                }else if(auto wide=std::get_if<CLVSIntBuffer::Wide>(&data);wide&&wide->capacity()<=max<size_t>(64,scratch.size()*4)){
                                    wide->reserve(scratch.size());wide->assign(scratch.begin(),scratch.end());reused=true;
                                }
                            }
                        }
                        if(!reused){dst->v=gc_make<LVSCompactIntList>(vector<int64_t>(scratch.begin(),scratch.end()));gc_maybe();}
                    }else{
                        ++lvm_local_calls;++lvm_fast_calls;
                        int64_t length=static_cast<int64_t>(scratch.size());C l,b;l.put_int(length);b.put_int(rank->length_bound);C value;
                        if(local_compare(rank->length_test,l,b)){value=rank->early_return;lvm_local_ops+=3;}
                        else{
                            int64_t selected=rank->rank_offset;
                            if(rank->rank_from_length){
#if defined(__GNUC__) || defined(__clang__)
                                if(__builtin_add_overflow(length,selected,&selected))throw Error("integer too large for index");
#else
                                cpp_int wide=cpp_int(length)+selected;if(wide<INT64_MIN||wide>INT64_MAX)throw Error("integer too large for index");selected=wide.convert_to<int64_t>();
#endif
                            }
                            if(selected<0)selected+=length;
                            if(selected<0||static_cast<uint64_t>(selected)>=scratch.size())throw Error("IndexError: index out of bounds");
                            value.put_int(local_order_statistic(scratch,static_cast<size_t>(selected)));lvm_local_ops+=5;
                        }
                        C result;result.coerce(value,program.result);
                        if(result.kind==K::Int&&(dst->type=="int"||dst->type=="any")&&dst->v&&
                           dst->v->type_id==LVSId::SmallInt&&dst->v.use_count()==1)static_cast<LVSSmallInt&>(*dst->v).value_=result.integer;
                        else dst->v=check(result.box(),dst->type);
                    }
                    index+=step;
                }
                return true;
            }
        }
    }
    while(more()){
        for(size_t j=0;j<callsite.count;++j){if(kind[j]==Arg::Counter)args[j]=integer_small(index);else if(kind[j]==Arg::Destination)args[j]=dst->v;}
        ++lvm_local_calls;++lvm_fast_calls;
        auto value=execute_local(f,std::span<const V>(args.data(),callsite.count));
        dst->v=check(std::move(value),dst->type);
        index+=step;
    }
    return true;
}
