#pragma once
#include <atomic>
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
        if(clvs_native_list(v)||clvs_native_tuple(v)||clvs_native_table(v)){
            auto r=v->clone();memo.emplace(v.get(),r);return r;
        }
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
        if(f->cls){full=true;return;}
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
    vector<Module> modules;
    vector<Function> functions;
    map<string,Binding> data;
    A args;
    string name;
};
enum class State {Created,Running,Done,Failed,Cancelled};
inline const char* status(State s){
    switch(s){case State::Created:return "CREATED";case State::Running:return "RUNNING";case State::Done:return "DONE";case State::Failed:return "FAILED";case State::Cancelled:return "CANCELLED";}return "UNKNOWN";
}
struct Task {
    int64_t id;
    unique_ptr<Snapshot> input;
    std::thread thread;
    std::atomic<State> state{State::Created};
    V result;
    string error;
    explicit Task(int64_t i,unique_ptr<Snapshot> s):id(i),input(std::move(s)){}
    void join(){if(thread.joinable())thread.join();}
    ~Task(){join();}
};
struct Manager {
    map<int64_t,unique_ptr<Task>> tasks;
    int64_t next=1;
    Task& get(int64_t id){auto it=tasks.find(id);if(it==tasks.end())throw Error("multitasks: unknown task");return *it->second;}
    int64_t create(unique_ptr<Snapshot> input){
        if(tasks.size()>=1024)throw Error("multitasks: task table full; release completed tasks");
        if(next==INT64_MAX)throw Error("multitasks: id limit");
        auto id=next++;tasks.emplace(id,make_unique<Task>(id,std::move(input)));return id;
    }
    void join_all(){for(auto& [id,t]:tasks)t->join();}
    bool running()const{for(auto& [id,t]:tasks)if(t->state.load()==State::Running)return true;return false;}
    ~Manager(){join_all();}
};
}
