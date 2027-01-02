#pragma once
#include "task_control.hpp"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <cstdlib>
#include <unordered_set>
#include <mutex>
#include <thread>

namespace multitasks_impl {
inline std::mutex console_mutex, calendar_mutex;
inline thread_local int64_t current_id=0;
inline thread_local bool worker=false;
inline bool supported_module(const string& n){
    return (n=="lumlan"&&lumino_legacy_syntax())||n=="Console"||n=="pkgExtension"||n=="math"||n=="time"||n=="random"||n=="smanip"||n=="rescon"||n=="multitasks";
}
// Detached data never enters the creating thread's GC registry. Its acyclic
// graph is exclusively owned by the task until copied into the worker GC.
// Packed integer buffers and tables may share immutable, reference-counted storage;
// each interpreter owns its Value wrapper and mutating operations detach.
struct NoGC {
    bool old=lvs_gc_enabled;
    NoGC(){lvs_gc_enabled=false;}
    ~NoGC(){lvs_gc_enabled=old;}
};
struct DataCopy {
    unordered_map<const Value*,V> memo;
    set<const Value*> path;
    A sources; // keep memo keys alive, including materialized packed items
    V copy(const V& v,unsigned depth=0){
        if(!v)return {};
        if(depth>128||path.count(v.get()))throw Error("multitasks: cyclic or deeply nested data cannot be transferred");
        if(auto i=memo.find(v.get());i!=memo.end())return i->second;
        sources.push_back(v);
        switch(v->type_id){
        case LVSId::Void:case LVSId::Unset:case LVSId::SmallInt:case LVSId::BigInt:
        case LVSId::Float:case LVSId::String:case LVSId::Bool:case LVSId::Complex:{
            auto r=v->clone();memo.emplace(v.get(),r);return r;}
        case LVSId::List:case LVSId::Tuple:case LVSId::Set:case LVSId::Bytes:case LVSId::Dict:break;
        default:throw Error("multitasks: unsupported transferable value "+v->k());
        }
        // Other representations are materialized only on their clone, not
        // on the source. Recursively detach every mutable child.
        // A packed integer list, tuple, dictionary or set contains no interpreter-local Value
        // children. Its clone has a distinct wrapper and shares only the
        // existing numeric backing with copy-on-write writes.
        // Do not call a() on this path: it would materialize every integer
        // and turn an inexpensive snapshot into hundreds of thousands of
        // heap allocations. Memoization still preserves aliases inside the
        // snapshot while its local GC registry never sees a foreign wrapper.
        auto scalar=clvs_scalar_list(v);
        if(clvs_native_list(v)||(scalar&&!scalar->live_aliases())||clvs_native_tuple(v)||clvs_native_table(v)||clvs_native_bytes(v)){
            auto r=v->clone();memo.emplace(v.get(),r);return r;
        }
        if(auto flat=clvs_flat_snapshot(v)){memo.emplace(v.get(),flat);return flat;}
        auto r=v->clone();path.insert(v.get());memo.emplace(v.get(),r);
        if(v->type_id==LVSId::Dict){
            for(auto& p:r->dict()){p.first=copy(p.first,depth+1);p.second=copy(p.second,depth+1);}
        }else for(auto& x:r->a())x=copy(x,depth+1);
        path.erase(v.get());return r;
    }
};
struct CodeCopy {
    unordered_map<const lvm::Code*,lvm::P> programs;
    unordered_map<const lvm::Function*,shared_ptr<lvm::Function>> functions;
    DataCopy values;
    unordered_map<const lvm::NameTable*,shared_ptr<lvm::NameTable>> names;
    lvm::P code(const lvm::P& p){
        if(!p)return {};
        if(auto i=programs.find(p.get());i!=programs.end())return i->second;
        auto r=make_shared<lvm::Code>(*p);programs.emplace(p.get(),r);
        if(p->symbols){auto& table=names[p->symbols.get()];if(!table)table=make_shared<lvm::NameTable>(*p->symbols);r->symbols=table;}
        for(auto& ins:r->ins){
            if(ins.constant)ins.constant=values.copy(ins.constant);
            for(auto& b:ins.blocks)b=code(b);
            if(ins.fn)ins.fn=fn(ins.fn);
            if(ins.site){
                ins.site=make_shared<lvm::CallSite>(*ins.site);
                ins.site->receiver=code(ins.site->receiver);
                for(auto& a:ins.site->args){a.code=code(a.code);a.callback_name=code(a.callback_name);a.callback_args=code(a.callback_args);a.callback_receiver=code(a.callback_receiver);}
            }
            // Typed recipes and immutable compact arithmetic code are
            // read-only after compilation; no scope/payload is retained.
        }
        return r;
    }
    shared_ptr<lvm::Function> fn(const shared_ptr<lvm::Function>& f){
        if(!f)return {};
        if(auto i=functions.find(f.get());i!=functions.end())return i->second;
        auto r=make_shared<lvm::Function>(*f);functions.emplace(f.get(),r);
        r->body=code(f->body);r->fast_body=code(f->fast_body);r->virtual_body=code(f->virtual_body);
        for(auto& p:r->params)p.fallback=code(p.fallback);
        return r;
    }
};
// Conservative dependency analysis of ordinary bytecode. We only prune
// root DATA bindings; supported modules and root functions remain installed
// exactly as before. Unknown or dynamic name resolution falls back to the
// complete snapshot. Lexical shadowing may keep extra data but never drops it.
struct SnapshotPlan {
    const S& root;
    bool full=false;
    set<string> names;
    std::unordered_set<const lvm::Function*> functions;
    std::unordered_set<const lvm::Code*> programs;
    explicit SnapshotPlan(const S& r):root(r){}
    void name(const string& n){
        if(full||n.empty()||!names.insert(n).second)return;
        auto found=root->data.find(n);
        if(found==root->data.end())return;
        const auto& v=found->second.v;
        if(!v)return;
        if(v->type_id==LVSId::Module){
            // Package methods and the legacy module resolve names by string.
            if(v->s()=="pkgExtension"||v->s()=="lumlan")full=true;
        }else if(v->type_id==LVSId::Function&&v->scope()==root)fn(v->bytecode());
    }
    void fn(const shared_ptr<lvm::Function>& f){
        if(full||!f||!functions.insert(f.get()).second)return;
        if(f->cls||f->deferred){full=true;return;}
        if(!f->module.empty())name(f->module);
        for(const auto& p:f->params)code(p.fallback);
        code(f->body);code(f->fast_body);code(f->virtual_body);
    }
    void site(const shared_ptr<lvm::CallSite>& s){
        if(full||!s)return;
        if(s->kind!=lvm::CallSite::Direct&&s->kind!=lvm::CallSite::Member){full=true;return;}
        if(s->kind==lvm::CallSite::Member&&(s->name=="method"||s->name=="function"||s->name=="pkgExtension")){
            full=true;return;
        }
        name(s->receiver_name);code(s->receiver);
        for(const auto& a:s->args){
            if(a.callback_name||a.callback_args||a.callback_receiver){full=true;return;}
            name(a.variable);code(a.code);
        }
    }
    void code(const lvm::P& p){
        if(full||!p||!programs.insert(p.get()).second)return;
        using O=lvm::Op;
        for(const auto& i:p->ins){
            if(full)return;
            switch(i.op){
            case O::Load:case O::Store:case O::CompoundName:case O::CompoundAttrName:
            case O::CallNamedDirect:case O::Each:case O::Declare:
                name(i.t);break;
            case O::GetAttr:case O::SetAttr:
                if(i.t=="method"||i.t=="function"||i.t=="pkgExtension"){full=true;return;}
                break;
            case O::Const:case O::Unary:case O::Binary:case O::Truth:
            case O::Jump:case O::JumpFalse:case O::JumpTrue:case O::Pop:
            case O::Format:case O::List:case O::Tuple:case O::Dict:case O::Set:
            case O::GetIndex:case O::Slice:case O::Call:case O::SetIndex:
            case O::Multi:case O::IfBlock:case O::While:case O::For:case O::Special:
            case O::Signal:case O::Switch:case O::Try:case O::LoadLocal:
            case O::Nop:case O::ArgPack:break;
            // Imports, definitions, selective module resolution, dynamic
            // calls and future unknown opcodes are deliberately conservative.
            default:full=true;return;
            }
            if(i.fn){full=true;return;}
            site(i.site);
            for(const auto& block:i.blocks)code(block);
        }
    }
    bool includes(const string& n)const{return full||names.count(n)!=0;}
};
struct Snapshot {
    struct Module {string alias,name;bool ready;};
    struct Function {string alias;shared_ptr<lvm::Function> fn;};
    struct NativeMember {string name,module;};
    vector<Module> modules;
    vector<NativeMember> native_members;
    vector<string> pending_defaults,dot_modules;
    bool dot_ready=false;
    vector<Function> functions;
    map<string,Binding> data;
    A args;
    string name;
};
enum class State {Created,Running,Done,Failed,Cancelled};
inline const char* status(State s){
    switch(s){case State::Created:return "CREATED";case State::Running:return "RUNNING";case State::Done:return "DONE";case State::Failed:return "FAILED";case State::Cancelled:return "CANCELLED";}return "UNKNOWN";
}
// A task's terminal state publishes its result/error. Waiting and final
// publication share a mutex so release() cannot destroy a task until the
// worker has notified its final waiter and stopped accessing it.
struct Task {
    int64_t id;
    unique_ptr<Snapshot> input;
    std::atomic<State> state{State::Created};
    std::mutex completion;
    std::condition_variable done;
    V result;
    string error;
    double timeout_seconds=0;
    task_control::Control control;
    MemoryBudget memory;
    explicit Task(int64_t i,unique_ptr<Snapshot> s):id(i),input(std::move(s)){}
    void finish(State terminal){
        lock_guard<mutex> lock(completion);
        auto reason=control.reason();
        if(reason!=task_control::Reason::None){terminal=State::Cancelled;result.reset();error=task_control::message(reason);}
        state.store(terminal);
        done.notify_all();
    }
    void join(){
        unique_lock<mutex> lock(completion);
        done.wait(lock,[this]{return state.load()!=State::Running;});
    }
    ~Task(){join();}
};
inline size_t pool_limit(){
    const char* configured=std::getenv("LUMINO_MULTITASKS_POOL_SIZE");
    if(!configured)return 64;
    string text(configured);size_t n=0;
    for(char c:text){
        if(c<'0'||c>'9'||n>1024)throw Error("multitasks: pool size must be 1..1024");
        n=n*10+size_t(c-'0');
    }
    if(n==0||n>1024)throw Error("multitasks: pool size must be 1..1024");
    return n;
}
// Grow lazily to the maximum outstanding work. Idle threads are reused by
// subsequent tasks, with a fresh Runtime and no interpreter state retained.
// Queued tasks count as RUNNING, and no new OS thread is allocated once the
// configured bound is reached. Only the main interpreter submits jobs.
struct Pool {
    const size_t limit=pool_limit();
    std::mutex mutex_;
    std::condition_variable available;
    vector<std::thread> threads;
    struct Job {Task* task=nullptr;function<State()> run;};
    std::deque<Job> jobs;
    size_t busy=0;
    bool stopping=false;
    Pool(){threads.reserve(limit);}
    void loop(){
        for(;;){
            Job job;
            {
                unique_lock<mutex> lock(mutex_);
                available.wait(lock,[this]{return stopping||!jobs.empty();});
                if(stopping&&jobs.empty())return;
                job=std::move(jobs.front());jobs.pop_front();++busy;
            }
            auto terminal=job.run();
            // Mark this worker available before publishing completion: the
            // common join/start sequence can then reuse it without a race
            // that creates needless additional OS threads.
            job.run={};
            {lock_guard<mutex> lock(mutex_);--busy;}
            job.task->finish(terminal); // last access: release() may now destroy it
        }
    }
    void submit(Task& task,function<State()> job){
        lock_guard<mutex> lock(mutex_);
        if(stopping)throw Error("multitasks: pool stopping");
        jobs.push_back({&task,std::move(job)});
        if(threads.size()<limit&&busy+jobs.size()>threads.size()){
            try{threads.emplace_back([this]{loop();});}
            catch(...){jobs.pop_back();throw;}
        }
        available.notify_one();
    }
    bool remove_queued(Task& task){
        lock_guard<mutex> lock(mutex_);
        auto i=find_if(jobs.begin(),jobs.end(),[&](const Job& j){return j.task==&task;});
        if(i==jobs.end())return false;
        jobs.erase(i);return true;
    }
    size_t size(){lock_guard<mutex> lock(mutex_);return threads.size();}
    ~Pool(){
        {lock_guard<mutex> lock(mutex_);stopping=true;available.notify_all();}
        for(auto& thread:threads)if(thread.joinable())thread.join();
    }
};
// Channels carry only detached, portable snapshots. Keep each queued Value
// out of every interpreter's GC; a receiving interpreter obtains a new copy.
// All blocking waits have a finite user-supplied timeout (default zero).
inline chrono::duration<double> channel_timeout(const A& a,size_t required){
    if(a.size()!=required&&a.size()!=required+1)throw Error("multitasks: incorrect number of channel arguments");
    double sec=a.size()==required?0.0:real(a.back());
    if(!std::isfinite(sec)||sec<0.0||sec>10.0)throw Error("multitasks: channel timeout must be 0..10 seconds");
    return chrono::duration<double>(sec);
}
struct Channel {
    const size_t capacity;
    std::mutex mutex_;
    std::condition_variable changed;
    std::deque<V> messages;
    bool closed=false;
    explicit Channel(size_t n):capacity(n){}
    bool send(const V& value,chrono::duration<double> timeout){
        V snapshot;
        {NoGC detached;DataCopy copy;snapshot=copy.copy(value);}
        unique_lock<mutex> lock(mutex_);
        auto ready=[this]{return closed||messages.size()<capacity;};
        if(!task_control::wait(changed,lock,timeout,ready))return false;
        if(closed)return false;
        messages.push_back(std::move(snapshot));changed.notify_all();return true;
    }
    V receive(chrono::duration<double> timeout){
        unique_lock<mutex> lock(mutex_);
        auto ready=[this]{return closed||!messages.empty();};
        if(!task_control::wait(changed,lock,timeout,ready))
            return arr({make_lumino_bool(false),val()},"tuple");
        if(messages.empty())return arr({make_lumino_bool(false),val()},"tuple");
        // Copy before popping so a failed allocation does not remove a message.
        DataCopy copy;auto result=arr({make_lumino_bool(true),copy.copy(messages.front())},"tuple");
        messages.pop_front();changed.notify_all();return result;
    }
    bool close(){
        lock_guard<mutex> lock(mutex_);
        if(closed)return false;
        closed=true;changed.notify_all();return true;
    }
    bool is_closed(){lock_guard<mutex> lock(mutex_);return closed;}
    size_t size(){lock_guard<mutex> lock(mutex_);return messages.size();}
};
struct Channels {
    std::mutex mutex_;
    map<int64_t,shared_ptr<Channel>> table;
    int64_t next=1;
    int64_t create(int64_t capacity){
        if(capacity<1||capacity>1024)throw Error("multitasks: channel capacity must be 1..1024");
        lock_guard<mutex> lock(mutex_);
        if(table.size()>=256)throw Error("multitasks: channel table full; release closed channels");
        if(next==INT64_MAX)throw Error("multitasks: channel id limit");
        auto id=next++;table.emplace(id,make_shared<Channel>(size_t(capacity)));return id;
    }
    shared_ptr<Channel> get(int64_t id){
        lock_guard<mutex> lock(mutex_);
        auto i=table.find(id);if(i==table.end())throw Error("multitasks: unknown channel");
        return i->second;
    }
    void release(int64_t id){
        lock_guard<mutex> lock(mutex_);
        auto i=table.find(id);if(i==table.end())throw Error("multitasks: unknown channel");
        auto channel=i->second;
        {lock_guard<mutex> channel_lock(channel->mutex_);
         if(!channel->closed||!channel->messages.empty())throw Error("multitasks: close and drain channel before release");}
        table.erase(i);
    }
};
inline thread_local Channels* worker_channels=nullptr;
struct Manager {
    map<int64_t,unique_ptr<Task>> tasks;
    int64_t next=1;
    Channels channels;
    Pool pool;
    Task& get(int64_t id){auto it=tasks.find(id);if(it==tasks.end())throw Error("multitasks: unknown task");return *it->second;}
    int64_t create(unique_ptr<Snapshot> input){
        if(tasks.size()>=1024)throw Error("multitasks: task table full; release completed tasks");
        if(next==INT64_MAX)throw Error("multitasks: id limit");
        auto id=next++;tasks.emplace(id,make_unique<Task>(id,std::move(input)));return id;
    }
    void refresh(Task& t){
        if(t.state.load()==State::Running&&t.control.reason()==task_control::Reason::Timeout&&pool.remove_queued(t)){
            t.input.reset();t.finish(State::Cancelled);
        }
    }
    bool stop(Task& t){
        {
            lock_guard<mutex> lock(t.completion);
            auto state=t.state.load();
            if(state!=State::Running&&state!=State::Created)return false;
            if(t.control.requested.exchange(true))return false;
            if(state==State::Created){t.input.reset();t.error="task cancelled";t.state.store(State::Cancelled);t.done.notify_all();return true;}
        }
        if(pool.remove_queued(t)){t.input.reset();t.finish(State::Cancelled);}
        return true;
    }
    void wait(Task& t){
        if(t.control.deadline!=task_control::Clock::time_point::max()){
            unique_lock<mutex> lock(t.completion);
            t.done.wait_until(lock,t.control.deadline,[&]{return t.state.load()!=State::Running;});
            lock.unlock();refresh(t);
        }
        t.join();
    }
    void join_all(){for(auto& [id,t]:tasks)wait(*t);}
    bool running()const{for(auto& [id,t]:tasks)if(t->state.load()==State::Running)return true;return false;}
    ~Manager(){join_all();} // Pool is joined before Channels and task table are destroyed.
};
}
