#pragma once
#include <atomic>
#include <cstdint>
// A diagnostic count of runtime-owned object constructions, not a count of
// allocator calls inside STL, OS libraries, or external native packages.
namespace adaptive_counts {
inline std::atomic<bool> enabled{false};
inline std::atomic<uint64_t> values{0},scopes{0},nodes{0},code_blocks{0};
[[gnu::cold,gnu::noinline]] inline void record(std::atomic<uint64_t>& counter) noexcept{counter.fetch_add(1,std::memory_order_relaxed);}
inline void add(std::atomic<uint64_t>& counter) noexcept{
    if(enabled.load(std::memory_order_relaxed)) [[unlikely]] record(counter);
}
inline void start(){values=0;scopes=0;nodes=0;code_blocks=0;enabled.store(true,std::memory_order_relaxed);}
inline void stop(){enabled.store(false,std::memory_order_relaxed);}
}
