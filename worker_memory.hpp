#pragma once
// Included after the native Value/Scope definitions. A bounded task charges
// an estimate of live managed data (not RSS); immutable backing is counted
// once per task, regardless of how many local wrappers refer to it.
namespace multitasks_impl {
struct MemoryEstimate {
    MemoryBudget& budget;
    uint64_t bytes=0;
    unordered_set<const void*> seen_values,seen_scopes,seen_storage;
    vector<V> values;
    vector<S> scopes;
    // Optional diagnostic-only attribution of reachable data by owning type.
    std::array<uint64_t,adaptive_counts::value_type_count>* by_type=nullptr;
    size_t max_nodes=0;
    void node_limit(){if(max_nodes&&values.size()+scopes.size()>=max_nodes)throw std::length_error("memory profile node limit");}
    void charge(uint64_t n){
        if(n>numeric_limits<uint64_t>::max()-bytes)bytes=numeric_limits<uint64_t>::max();else bytes+=n;
        if(bytes>budget.limit)budget.publish(bytes);
    }
    void array(size_t n,size_t width){
        if(width&&n>numeric_limits<uint64_t>::max()/width)charge(numeric_limits<uint64_t>::max());
        else charge(uint64_t(n)*width);
    }
    void value(const V& v){if(v&&seen_values.insert(v.get()).second){node_limit();charge(64);if(by_type)(*by_type)[static_cast<unsigned>(v->type_id)]+=64;values.push_back(v);}}
    void scope(const S& s){if(s&&seen_scopes.insert(s.get()).second){node_limit();charge(sizeof(Scope));scopes.push_back(s);}}
    bool storage(const void* p){return p&&seen_storage.insert(p).second;}
    void hash(const CLVSHashIndex& h){array(h.flat.capacity(),sizeof(CLVSHashIndex::Slot));array(h.entries.size(),48);}
    void integer_buffer(const CLVSIntBuffer& b){
        if(!storage(b.data.get()))return;
        charge(sizeof(CLVSIntBuffer::Data));
        if(auto p=get_if<CLVSIntBuffer::Narrow>(b.data.get()))array(p->capacity(),sizeof(int32_t));
        if(auto p=get_if<CLVSIntBuffer::Wide>(b.data.get()))array(p->capacity(),sizeof(int64_t));
    }
    void flat(const CLVSFlatStorage& f){
        if(!storage(f.backing.get()))return;
        charge(sizeof(CLVSFlatPayload));array(f.backing->atoms.capacity(),sizeof(CLVSFlatAtom));
        array(f.backing->index.size(),48);
        for(auto& a:f.backing->atoms){
            if(auto p=get_if<string>(&a.payload))charge(p->capacity());
            else if(auto p=get_if<shared_ptr<const string>>(&a.payload)){if(storage(p->get()))charge((*p)->capacity());}
            else if(auto p=get_if<cpp_int>(&a.payload))array(p->backend().size(),sizeof(*p->backend().limbs()));
        }
    }
    void inspect(const V& v){
        const auto before=bytes;
        switch(v->type_id){
        case LVSId::String:{
            auto& x=static_cast<const LVSString&>(*v);
            if(!x.frozen()||storage(x.shared_payload()))charge(x.sread().capacity());
            if(!x.frozen()&&storage(x.shared_payload()))charge(x.sread().size());
            break;
        }
        case LVSId::BigInt:{auto& x=static_cast<const LVSBigInt&>(*v).value_;array(x.backend().size(),sizeof(*x.backend().limbs()));break;}
        case LVSId::List:{auto& x=static_cast<const LVSList&>(*v);array(x.a_.capacity(),sizeof(V));flat(x.flat);if(auto p=clvs_native_list(v))integer_buffer(p->native_values);if(auto p=clvs_scalar_list(v))charge(p->bytes());break;}
        case LVSId::Tuple:{auto& x=static_cast<const LVSTuple&>(*v);array(x.a_.capacity(),sizeof(V));if(auto p=clvs_native_tuple(v))integer_buffer(p->native_values);else if(auto p=dynamic_cast<const CLVSFixedTupleStorage*>(v.get()))if(!p->legacy)array(p->length,sizeof(V));break;}
        case LVSId::Set:{auto& x=static_cast<const LVSSet&>(*v);array(x.a_.capacity(),sizeof(V));flat(x.flat);if(auto p=dynamic_cast<const LVSIndexedSet*>(v.get()))hash(p->index);break;}
        case LVSId::Dict:{auto& x=static_cast<const LVSDict&>(*v);array(x.dict_.capacity(),sizeof(pair<V,V>));flat(x.flat);if(auto p=dynamic_cast<const LVSIndexedDict*>(v.get()))hash(p->index);break;}
        case LVSId::Bytes:{if(auto p=clvs_native_bytes(v)){charge(p->capacity());break;}auto& x=static_cast<const LVSBytes&>(*v);array(x.a_.capacity(),sizeof(V));break;}
        default:break;
        }
        if(auto p=clvs_native_table(v);p&&storage(p->data.get())){
            auto& x=*p->data;charge(sizeof(CLVSPackedIntTable::Storage));
            array(x.native_items.capacity(),sizeof(pair<int64_t,int64_t>));
            array(x.dense_values.capacity(),sizeof(int64_t));array(x.occupied.capacity(),sizeof(uint64_t));
            array(x.order.capacity(),sizeof(uint32_t));array(x.positions.capacity(),sizeof(uint32_t));hash(x.native_index);
        }
        if(by_type)(*by_type)[static_cast<unsigned>(v->type_id)]+=bytes-before;
        if(v->type_id==LVSId::Bytes&&!clvs_native_bytes(v))for(auto& i:static_cast<const LVSBytes&>(*v).a_)value(i);
        gc_value_edges(v,[this](const V& x){value(x);},[this](const S& s){scope(s);});
    }
    void run(const V& extra,bool include_registry=true){
        // Scope registry also covers temporary local scopes not rooted in
        // the worker's global bindings. Weak Value registry covers boxed
        // collection temporaries on the evaluation stack.
        value(extra);
        if(include_registry){for(auto& w:lvs_gc_values)value(w.lock());
        for(auto& w:lvs_gc_scopes)scope(w.lock());}
        size_t vi=0,si=0;
        while(vi<values.size()||si<scopes.size()){
            if(si<scopes.size()){
                auto s=scopes[si++];scope(s->parent());
                for(const auto& [name,b]:s->data){charge(96+name.size()+b.type.size());value(b.v);}
            }else{auto v=values[vi++];inspect(v);}
        }
    }
};
inline void memory_checkpoint(bool force=false,const V& extra={}){
    auto b=active_memory_budget;if(!b||!b->limit)return;
    if(b->exceeded)throw MemoryLimitExceeded{};
    if(!force&&++b->ticks<8)return;
    b->ticks=0;
    // Remove unreachable cycles before measuring; ordinary externally owned
    // values stay alive. Avoid running on every opcode with a disabled limit.
    gc_collect();
    MemoryEstimate estimate{*b};estimate.run(extra);b->publish(estimate.bytes);
}
inline void memory_poll(){memory_checkpoint();}
}
