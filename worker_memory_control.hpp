#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <limits>
namespace multitasks_impl {
struct MemoryLimitExceeded {};
struct MemoryBudget {
    uint64_t limit=0;
    std::atomic<uint64_t> usage{0},peak{0};
    unsigned ticks=0;
    bool exceeded=false;
    void publish(uint64_t bytes){
        usage.store(bytes);
        auto p=peak.load();if(bytes>p)peak.store(bytes);
        if(bytes>limit){exceeded=true;throw MemoryLimitExceeded{};}
    }
};
inline thread_local MemoryBudget* active_memory_budget=nullptr;
inline void memory_poll();
inline void memory_preflight(size_t count,size_t item=1){
    auto b=active_memory_budget;if(!b||!b->limit)return;
    if(b->exceeded)throw MemoryLimitExceeded{};
    if(item&&count>b->limit/item){
        b->publish(count>std::numeric_limits<uint64_t>::max()/item?std::numeric_limits<uint64_t>::max():uint64_t(count)*item);
    }
}
}
