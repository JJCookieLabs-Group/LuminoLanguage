#pragma once
#include <atomic>
#include <cstdint>
#include <array>
#include <cstddef>
// A diagnostic count of runtime-owned object constructions, not a count of
// allocator calls inside STL, OS libraries, or external native packages.
namespace adaptive_counts {
inline std::atomic<bool> enabled{false};
inline std::atomic<uint64_t> values{0},scopes{0},nodes{0},code_blocks{0};
// Cumulative shallow boxed-object allocation traffic, not retained heap.
inline constexpr std::size_t value_type_count=24;
struct ValueAllocation {std::atomic<uint64_t> count{0},shallow_bytes{0};};
inline std::array<ValueAllocation,value_type_count> allocations{};
struct AllocationTotals {uint64_t count=0,bytes=0;};
inline thread_local AllocationTotals thread_allocations;
[[gnu::cold,gnu::noinline]] inline void record_allocation(unsigned type,uint64_t bytes) noexcept{
    if(type>=value_type_count)return;
    allocations[type].count.fetch_add(1,std::memory_order_relaxed);
    allocations[type].shallow_bytes.fetch_add(bytes,std::memory_order_relaxed);
    ++thread_allocations.count;thread_allocations.bytes+=bytes;
}
inline void allocation(unsigned type,uint64_t bytes) noexcept{
    if(enabled.load(std::memory_order_relaxed)) [[unlikely]] record_allocation(type,bytes);
}
inline std::atomic<uint64_t> deferred_functions{0},materialized_functions{0},compiled_functions{0},lazy_cache_hits{0},lazy_cache_misses{0};
[[gnu::cold,gnu::noinline]] inline void record(std::atomic<uint64_t>& counter) noexcept{counter.fetch_add(1,std::memory_order_relaxed);}
inline void add(std::atomic<uint64_t>& counter) noexcept{
    if(enabled.load(std::memory_order_relaxed)) [[unlikely]] record(counter);
}
inline void start(){for(auto& a:allocations){a.count=0;a.shallow_bytes=0;}thread_allocations={};values=0;scopes=0;nodes=0;code_blocks=0;deferred_functions=0;materialized_functions=0;compiled_functions=0;lazy_cache_hits=0;lazy_cache_misses=0;enabled.store(true,std::memory_order_relaxed);}
inline void stop(){enabled.store(false,std::memory_order_relaxed);}
}
