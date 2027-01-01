#pragma once
// Opt-in observed runtime stack. Each worker owns its chain; error snapshots
// belong to the exception, not mutable global last-error state.
namespace diagnostics_stack {
inline bool enabled=false; // Set before runtime/worker creation, never changed while running.
struct Entry { string name; int call_line; };
struct Frame;
inline thread_local Frame* current=nullptr;
struct Frame {
    Frame* previous=nullptr;
    string_view name;
    int call_line=0;
    bool active=false;
    explicit Frame(string_view n,int line) noexcept: name(n),call_line(line),active(enabled){
        if(active) [[unlikely]] {previous=current;current=this;}
    }
    Frame(const Frame&)=delete;
    Frame& operator=(const Frame&)=delete;
    ~Frame(){if(active) [[unlikely]] current=previous;}
};
// LVCS keeps its existing control flow and recursion limits. Only observed
// virtual transfers allocate diagnostic records; a tail transfer replaces the
// last record at that depth instead of retaining unbounded history.
struct VirtualFrames {
    struct Owned {
        size_t depth;
        string name;
        Frame frame;
        Owned(size_t d,string_view n,int line):depth(d),name(n),frame(name,line){}
    };
    vector<unique_ptr<Owned>> frames;
    void transfer(size_t depth,string_view name,int line){
        if(!frames.empty()&&frames.back()->depth==depth){
            auto& tail=*frames.back();tail.name=name;tail.frame.name=tail.name;tail.frame.call_line=line;
        }else frames.push_back(make_unique<Owned>(depth,name,line));
    }
    void restore(size_t depth){while(!frames.empty()&&frames.back()->depth>depth)frames.pop_back();}
    ~VirtualFrames(){while(!frames.empty())frames.pop_back();}
};
inline vector<Entry> snapshot(){
    vector<Entry> result;
    if(enabled) [[unlikely]] for(auto f=current;f;f=f->previous)result.push_back({string(f->name),f->call_line});
    return result;
}
}
