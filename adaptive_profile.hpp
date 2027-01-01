#pragma once
#include <mutex>
#ifdef __APPLE__
#include <libproc.h>
#endif
namespace adaptive_profile {
using Clock=chrono::steady_clock;
inline double ms(Clock::duration d){return chrono::duration<double,milli>(d).count();}
inline optional<uint64_t> resident(){try{return rescon_impl::memory();}catch(...){return {};}}
inline optional<uint64_t> peak(){try{
#ifdef __APPLE__
    struct rusage r{};if(getrusage(RUSAGE_SELF,&r)==0)return uint64_t(r.ru_maxrss);
    return {};
#else
    return rescon_impl::peak();
#endif
}catch(...){return {};}}
struct IO{optional<uint64_t> read,write;};
inline IO io(){
#ifdef _WIN32
    IO_COUNTERS c{};if(GetProcessIoCounters(GetCurrentProcess(),&c))return {c.ReadTransferCount,c.WriteTransferCount};
#elif defined(__linux__)
    ifstream f("/proc/self/io");string name;uint64_t value;IO d;
    while(f>>name>>value){if(name=="read_bytes:")d.read=value;else if(name=="write_bytes:")d.write=value;}
    return d;
#elif defined(__APPLE__)
    rusage_info_v2 r{};if(proc_pid_rusage(getpid(),RUSAGE_INFO_V2,reinterpret_cast<rusage_info_t*>(&r))==0)return {r.ri_diskio_bytesread,r.ri_diskio_byteswritten};
#endif
    return {};
}
inline optional<uint64_t> delta(optional<uint64_t>a,optional<uint64_t>b){if(a&&b&&*b>=*a)return *b-*a;return {};}
inline string quote(string_view s){
    string out="\"";constexpr char hex[]="0123456789abcdef";
    for(unsigned char c:s){if(c=='"'||c=='\\'){out+='\\';out+=char(c);}
        else if(c<32){out+="\\u00";out+=hex[c>>4];out+=hex[c&15];}else out+=char(c);}
    out+='"';return out;
}
struct Counter{
    uint64_t calls=0,self_allocations=0,inclusive_allocations=0,self_shallow_bytes=0,inclusive_shallow_bytes=0;
    double inclusive_ms=0,self_ms=0,min_ms=0,max_ms=0;
};
inline constexpr string_view allocation_types[]={"void","small_int","big_int","float","string","bool","list","tuple","set","bytes","dict","complex","native","function","class","instance","module","enum","enum_value","unset","named","string_view","web_callback","web_element"};
static_assert(size(allocation_types)==adaptive_counts::value_type_count);
struct Session;
inline atomic<Session*> current{nullptr};
struct Session{
    Clock::time_point main_start;
    string mode,storage="expanded-memory";
    bool json=false;
    int exit_code=0;
    double startup_ms=0,compile_ms=0,runtime_init_ms=0,execution_ms=0,measurement_ms=0;
    optional<uint64_t> initial_rss,bytecode_bytes,root_managed_bytes;
    optional<uint64_t> root_scope_bytes;
    std::array<uint64_t,adaptive_counts::value_type_count> root_by_type{};
    string_view root_snapshot_status="not_run";
    optional<bool> cache_hit;
    IO start_io;
    uint64_t generic_instructions=0,generic_loops=0,optimized_loops=0,fast_calls=0,local_ops=0,register_ops=0;
    uint64_t streamed_statements=0,peak_statement_instructions=0;
    atomic<uint64_t> lazy_compile_ns{0},lazy_materialize_ns{0};
    mutex lock;
    map<string,Counter> functions;
    Session(Clock::time_point start,string m,bool j):main_start(start),mode(std::move(m)),json(j){
        if(mode=="disk")storage="mapped-disk";else if(mode=="progressive")storage="streamed-statements";else if(mode=="lazy"||mode=="lazy-cache")storage="deferred-functions";
        startup_ms=ms(Clock::now()-main_start);initial_rss=resident();start_io=io();
        adaptive_counts::start();current.store(this,memory_order_release);
    }
    void add(string_view name,double elapsed,double self,adaptive_counts::AllocationTotals total,adaptive_counts::AllocationTotals own)noexcept{
        try{lock_guard<mutex> guard(lock);auto& item=functions[string(name)];
            item.min_ms=item.calls?min(item.min_ms,elapsed):elapsed;item.max_ms=max(item.max_ms,elapsed);
            ++item.calls;item.inclusive_ms+=elapsed;item.self_ms+=self;
            item.inclusive_allocations+=total.count;item.self_allocations+=own.count;
            item.inclusive_shallow_bytes+=total.bytes;item.self_shallow_bytes+=own.bytes;
        }catch(...){}
    }
    void measure_bytecode(const lvm::P& program){
        auto begin=Clock::now();
        try{auto data=lmc::encode(program);bytecode_bytes=data.size();}catch(...){}
        measurement_ms+=ms(Clock::now()-begin);
    }
    template<class Runtime> void collect(const Runtime& r,bool root_snapshot=false)noexcept{
        lock_guard<mutex> guard(lock);generic_instructions+=r.lvm_instructions;generic_loops+=r.lvm_generic_loops;optimized_loops+=r.vm_loops;
        fast_calls+=r.lvm_fast_calls;local_ops+=r.lvm_local_ops;register_ops+=r.lvm_register_ops;
        // Only main runtime's final reachable graph: not a simultaneous worker
        // peak, and never materialize compact collections just for profiling.
        if(root_snapshot&&r.root){
            const auto begin=Clock::now();
            try{
                multitasks_impl::MemoryBudget budget;budget.limit=numeric_limits<uint64_t>::max();
                multitasks_impl::MemoryEstimate estimate{budget};
                std::array<uint64_t,adaptive_counts::value_type_count> by_type{};
                estimate.by_type=&by_type;estimate.max_nodes=500000;
                estimate.scope(r.root);estimate.run({},false);
                uint64_t value_bytes=0;for(auto n:by_type)value_bytes+=n;
                root_by_type=by_type;root_managed_bytes=estimate.bytes;root_scope_bytes=estimate.bytes-value_bytes;
                root_snapshot_status="complete";
            }catch(...){root_managed_bytes.reset();root_scope_bytes.reset();root_by_type={};root_snapshot_status="unavailable_or_node_limit";}
            measurement_ms+=ms(Clock::now()-begin);
        }
    }
    ~Session()noexcept{
        current.store(nullptr,memory_order_release);adaptive_counts::stop();
        try{
            auto total=ms(Clock::now()-main_start);auto memory_peak=peak();auto final_rss=resident();auto end_io=io();uint64_t calls=0;
            for(const auto& [name,c]:functions)calls+=c.calls;
            vector<pair<string_view,const Counter*>> ranked;for(const auto& [name,c]:functions)ranked.emplace_back(name,&c);
            stable_sort(ranked.begin(),ranked.end(),[](auto a,auto b){return a.second->self_ms>b.second->self_ms;});
            vector<unsigned> memory_rank;for(unsigned i=0;i<adaptive_counts::value_type_count;++i)if(adaptive_counts::allocations[i].count.load())memory_rank.push_back(i);
            stable_sort(memory_rank.begin(),memory_rank.end(),[](auto a,auto b){return adaptive_counts::allocations[a].shallow_bytes.load()>adaptive_counts::allocations[b].shallow_bytes.load();});
            auto val=[](optional<uint64_t> n){return n?to_string(*n):string("null");};
            ostringstream out;out<<fixed<<setprecision(6);
            if(json){
                out<<"{\"mode\":"<<quote(mode)<<",\"bytecode_storage\":"<<quote(storage)<<",\"low_memory\":"<<(adaptive_low_memory_enabled?"true":"false")<<",\"exit_code\":"<<exit_code
                   <<",\"startup_ms\":"<<startup_ms<<",\"compile_or_load_ms\":"<<compile_ms
                   <<",\"runtime_init_ms\":"<<runtime_init_ms<<",\"execution_ms\":"<<execution_ms
                   <<",\"measurement_overhead_ms\":"<<measurement_ms<<",\"total_since_main_ms\":"<<total
                   <<",\"initial_rss_bytes\":"<<val(initial_rss)<<",\"peak_rss_bytes\":"<<val(memory_peak)
                   <<",\"final_rss_bytes\":"<<val(final_rss)<<",\"bytecode_bytes\":"<<val(bytecode_bytes)<<",\"cache_hit\":"<<(cache_hit?(*cache_hit?"true":"false"):"null")
                   <<",\"disk_read_bytes\":"<<val(delta(start_io.read,end_io.read))<<",\"disk_write_bytes\":"<<val(delta(start_io.write,end_io.write))
#ifdef _WIN32
                   <<",\"io_metric\":\"process I/O transfer counters (not disk-only)\""
#elif defined(__linux__)
                   <<",\"io_metric\":\"Linux process storage I/O counters\""
#elif defined(__APPLE__)
                   <<",\"io_metric\":\"macOS process storage I/O counters\""
#else
                   <<",\"io_metric\":\"unavailable\""
#endif
                   <<",\"object_constructions\":{\"values\":"<<adaptive_counts::values.load()<<",\"scopes\":"<<adaptive_counts::scopes.load()<<",\"ast_nodes\":"<<adaptive_counts::nodes.load()<<",\"bytecode_blocks\":"<<adaptive_counts::code_blocks.load()<<"}"
                   <<",\"generic_instructions\":"<<generic_instructions<<",\"generic_loop_dispatches\":"<<generic_loops<<",\"optimized_loop_dispatches\":"<<optimized_loops
                   <<",\"optimized_fast_call_events\":"<<fast_calls<<",\"optimized_local_operations\":"<<local_ops<<",\"register_operations\":"<<register_ops
                   <<",\"deferred_functions\":"<<adaptive_counts::deferred_functions.load()<<",\"materialized_functions\":"<<adaptive_counts::materialized_functions.load()<<",\"compiled_deferred_functions\":"<<adaptive_counts::compiled_functions.load()<<",\"lazy_cache_hits\":"<<adaptive_counts::lazy_cache_hits.load()<<",\"lazy_cache_misses\":"<<adaptive_counts::lazy_cache_misses.load()
                   <<",\"lazy_compilation_cumulative_ms\":"<<double(lazy_compile_ns.load())/1000000.0<<",\"lazy_materialization_cumulative_ms\":"<<double(lazy_materialize_ns.load())/1000000.0
                   <<",\"streamed_statements\":"<<streamed_statements<<",\"peak_top_level_statement_instructions\":"<<peak_statement_instructions
                   <<",\"observed_function_calls\":"<<calls<<",\"function_timing_scope\":\"observed dispatches including LVCS transfers; fused/inlined calls may not be individually timed\",\"functions\":[";
                bool first=true;for(const auto& [name,ptr]:ranked){const auto& c=*ptr;if(!first)out<<',';first=false;
                    out<<"{\"name\":"<<quote(name)<<",\"calls\":"<<c.calls<<",\"inclusive_ms\":"<<c.inclusive_ms<<",\"self_ms\":"<<c.self_ms<<",\"min_ms\":"<<c.min_ms<<",\"max_ms\":"<<c.max_ms<<",\"mean_ms\":"<<c.inclusive_ms/c.calls
                       <<",\"inclusive_boxed_allocations\":"<<c.inclusive_allocations<<",\"self_boxed_allocations\":"<<c.self_allocations<<",\"inclusive_shallow_bytes\":"<<c.inclusive_shallow_bytes<<",\"self_shallow_bytes\":"<<c.self_shallow_bytes<<'}';}
                out<<"],\"memory_metric\":\"cumulative boxed-value allocation traffic, not retained heap; excludes backing storage and allocator overhead\",\"allocations_by_type\":[";
                first=true;for(auto id:memory_rank){if(!first)out<<',';first=false;const auto& a=adaptive_counts::allocations[id];out<<"{\"type\":"<<quote(allocation_types[id])<<",\"count\":"<<a.count.load()<<",\"shallow_bytes\":"<<a.shallow_bytes.load()<<'}';}
                out<<"],\"root_memory_snapshot_status\":"<<quote(root_snapshot_status)
                   <<",\"root_managed_estimated_bytes\":"<<val(root_managed_bytes)<<",\"root_scope_estimated_bytes\":"<<val(root_scope_bytes)
                   <<",\"root_estimated_bytes_by_type\":[";
                first=true;for(unsigned i=0;i<root_by_type.size();++i)if(root_by_type[i]){if(!first)out<<',';first=false;out<<"{\"type\":"<<quote(allocation_types[i])<<",\"estimated_bytes\":"<<root_by_type[i]<<'}';}
                out<<"]}\n";
            }else{
                out<<"[Lumino profile] "<<mode<<(adaptive_low_memory_enabled?" (low memory)":"")<<" | exit "<<exit_code<<"\n"
                   <<"Startup after main (ms): "<<startup_ms<<"\nCompilation or bytecode load (ms): "<<compile_ms<<"\nRuntime initialization (ms): "<<runtime_init_ms<<"\nExecution (ms): "<<execution_ms<<"\nTotal since main (ms): "<<total<<"\n"
                   <<"Initial RSS (bytes): "<<val(initial_rss)<<"\nPeak RSS (bytes): "<<val(memory_peak)<<"\nLMC bytes: "<<val(bytecode_bytes)<<"\nCache hit: "<<(cache_hit?(*cache_hit?"yes":"no"):"n/a")<<"\n"
                   <<"Runtime object constructions: "<<adaptive_counts::values.load()<<" values, "<<adaptive_counts::scopes.load()<<" scopes, "<<adaptive_counts::nodes.load()<<" AST nodes, "<<adaptive_counts::code_blocks.load()<<" bytecode blocks\n"
                   <<"Generic instructions: "<<generic_instructions<<"\nOptimized local operations: "<<local_ops<<"\nGeneric/optimized loop dispatches: "<<generic_loops<<"/"<<optimized_loops<<"\nObserved calls: "<<calls<<" (optimized fast-path events: "<<fast_calls<<")\n";
                out<<"Function | calls | self ms | inclusive ms | min/max ms | own boxed bytes\n";
                for(const auto& [name,ptr]:ranked){const auto& c=*ptr;out<<"  "<<name<<" | "<<c.calls<<" | "<<c.self_ms<<" | "<<c.inclusive_ms<<" | "<<c.min_ms<<"/"<<c.max_ms<<" | "<<c.self_shallow_bytes<<"\n";}
                out<<"Final RSS (bytes): "<<val(final_rss)<<"\nBoxed object allocations by type (cumulative shallow bytes, not retained memory):\n";
                for(auto id:memory_rank){const auto& a=adaptive_counts::allocations[id];out<<"  "<<allocation_types[id]<<" | "<<a.count.load()<<" allocations | "<<a.shallow_bytes.load()<<" bytes\n";}
                out<<"Final main-root managed estimate (bytes, not RSS): "<<val(root_managed_bytes)<<" ("<<root_snapshot_status<<")\n";
                for(unsigned i=0;i<root_by_type.size();++i)if(root_by_type[i])out<<"  "<<allocation_types[i]<<" | "<<root_by_type[i]<<" estimated reachable bytes\n";
                if(adaptive_counts::deferred_functions.load())out<<"Lazy functions: "<<adaptive_counts::deferred_functions.load()<<" deferred, "<<adaptive_counts::materialized_functions.load()<<" materialized, "<<adaptive_counts::compiled_functions.load()<<" compiled, "<<adaptive_counts::lazy_cache_hits.load()<<" cache hits; lazy compilation cumulative "<<double(lazy_compile_ns.load())/1000000.0<<" ms\n";
                if(streamed_statements)out<<"Streamed statements: "<<streamed_statements<<" | largest top-level block: "<<peak_statement_instructions<<" instructions\n";
                out<<"Timing includes instrumentation; fused/inlined calls may not be individually timed.\n";
            }
            cerr<<out.str();
        }catch(...){}
    }
};
struct Trace{
    Session* session=nullptr;string_view name;Clock::time_point start;
    inline static thread_local Trace* active=nullptr;
    Trace* parent=nullptr;Clock::duration children{};
    adaptive_counts::AllocationTotals initial{},child_allocations{};
    explicit Trace(string_view n):session(current.load(memory_order_acquire)),name(n){
        if(session) [[unlikely]] {start=Clock::now();parent=active;active=this;initial=adaptive_counts::thread_allocations;}
    }
    Trace(const Trace&)=delete;Trace& operator=(const Trace&)=delete;
    ~Trace(){if(session) [[unlikely]] {
        auto elapsed=Clock::now()-start;active=parent;
        auto end=adaptive_counts::thread_allocations;
        adaptive_counts::AllocationTotals total{end.count-initial.count,end.bytes-initial.bytes};
        if(parent){parent->children+=elapsed;parent->child_allocations.count+=total.count;parent->child_allocations.bytes+=total.bytes;}
        session->add(name,ms(elapsed),ms(max(Clock::duration::zero(),elapsed-children)),total,
                     {total.count-child_allocations.count,total.bytes-child_allocations.bytes});
    }}
};
// Keep a bounded stack of observed virtual call segments. Tail transfers
// finish the previous segment at that depth instead of retaining history.
struct VirtualTraces{
    struct Owned{
        size_t depth;string name;Trace trace;
        Owned(size_t d,string_view n):depth(d),name(n),trace(name){}
    };
    vector<unique_ptr<Owned>> frames;
    void transfer(size_t depth,string_view name){
        if(!frames.empty()&&frames.back()->depth==depth)frames.pop_back();
        frames.push_back(make_unique<Owned>(depth,name));
    }
    void restore(size_t depth){while(!frames.empty()&&frames.back()->depth>depth)frames.pop_back();}
    ~VirtualTraces(){while(!frames.empty())frames.pop_back();}
};
template<class Runtime>struct RuntimeTrace{
    Session* session;Runtime& runtime;Clock::time_point start;
    RuntimeTrace(Session* p,Runtime& r):session(p),runtime(r){if(session) [[unlikely]] start=Clock::now();}
    ~RuntimeTrace(){if(session){session->execution_ms+=ms(Clock::now()-start);session->collect(runtime,true);}}
};
}
