#pragma once
#include "worker_memory_control.hpp"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <thread>
namespace task_control {
using Clock=std::chrono::steady_clock;
enum class Reason{None,Stopped,Timeout};
struct Cancelled {Reason reason;}; // deliberately not std::exception: language except cannot catch it
inline const char* message(Reason r){return r==Reason::Timeout?"task time limit exceeded":"task cancelled";}
struct Control{
    std::atomic<bool> requested{false};
    Clock::time_point deadline=Clock::time_point::max();
    Reason reason() const{
        if(requested.load(std::memory_order_relaxed))return Reason::Stopped;
        if(deadline!=Clock::time_point::max()&&Clock::now()>=deadline)return Reason::Timeout;
        return Reason::None;
    }
};
inline thread_local Control* current=nullptr;
inline thread_local unsigned ticks=0;
inline void poll(){if(current){auto r=current->reason();if(r!=Reason::None)throw Cancelled{r};multitasks_impl::memory_poll();}}
inline void tick(){if(current&&((++ticks&255)==0))poll();}
inline void sleep(double seconds){
    if(!current){std::this_thread::sleep_for(std::chrono::duration<double>(seconds));return;}
    auto started=Clock::now();
    for(;;){
        poll();
        double remain=seconds-std::chrono::duration<double>(Clock::now()-started).count();
        if(remain<=0)return;
        std::this_thread::sleep_for(std::chrono::duration<double>(remain<0.01?remain:0.01));
    }
}
template<class Lock,class Pred> bool wait(std::condition_variable& cv,Lock& lock,std::chrono::duration<double> timeout,Pred ready){
    if(!current)return ready()||(timeout.count()!=0&&cv.wait_for(lock,timeout,ready));
    auto started=Clock::now();
    for(;;){
        poll();
        if(ready())return true;
        double remain=timeout.count()-std::chrono::duration<double>(Clock::now()-started).count();
        if(remain<=0)return false;
        cv.wait_for(lock,std::chrono::duration<double>(remain<0.01?remain:0.01));
    }
}
}
