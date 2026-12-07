#pragma once
#ifdef _WIN32
#include <psapi.h>
#else
#include <sys/resource.h>
#include <unistd.h>
#endif
namespace rescon_impl {
inline void arity(const A& a,size_t n){if(a.size()!=n)throw Error("rescon: incorrect number of arguments");}
inline uint64_t memory(){
#ifdef _WIN32
 PROCESS_MEMORY_COUNTERS p{};if(!GetProcessMemoryInfo(GetCurrentProcess(),&p,sizeof(p)))throw Error("rescon: memory unavailable");return p.WorkingSetSize;
#else
 std::ifstream f("/proc/self/statm");uint64_t total=0,rss=0;long page=sysconf(_SC_PAGESIZE);if(!(f>>total>>rss)||page<=0)throw Error("rescon: memory unavailable");return rss*uint64_t(page);
#endif
}
inline uint64_t peak(){
#ifdef _WIN32
 PROCESS_MEMORY_COUNTERS p{};if(!GetProcessMemoryInfo(GetCurrentProcess(),&p,sizeof(p)))throw Error("rescon: peak unavailable");return p.PeakWorkingSetSize;
#else
 struct rusage r{};if(getrusage(RUSAGE_SELF,&r)!=0)throw Error("rescon: peak unavailable");return uint64_t(r.ru_maxrss)*1024;
#endif
}
inline uint64_t physical(bool available){
#ifdef _WIN32
 MEMORYSTATUSEX m{};m.dwLength=sizeof(m);if(!GlobalMemoryStatusEx(&m))throw Error("rescon: physical memory unavailable");return available?m.ullAvailPhys:m.ullTotalPhys;
#else
 std::ifstream f("/proc/meminfo");string key;uint64_t value;string unit;while(f>>key>>value>>unit)if(key==(available?"MemAvailable:":"MemTotal:"))return value*1024;throw Error("rescon: physical memory unavailable");
#endif
}
inline double cpu_seconds(){
#ifdef _WIN32
 FILETIME c,e,k,u;if(!GetProcessTimes(GetCurrentProcess(),&c,&e,&k,&u))throw Error("rescon: CPU time unavailable");auto ticks=[](FILETIME t){return (uint64_t(t.dwHighDateTime)<<32)|t.dwLowDateTime;};return (ticks(k)+ticks(u))/10000000.0;
#else
 struct rusage r{};if(getrusage(RUSAGE_SELF,&r)!=0)throw Error("rescon: CPU time unavailable");return r.ru_utime.tv_sec+r.ru_stime.tv_sec+(r.ru_utime.tv_usec+r.ru_stime.tv_usec)/1000000.0;
#endif
}
struct Controller{
 using Clock=std::chrono::steady_clock;
 Clock::time_point start=Clock::now();
 double elapsed() const{return std::chrono::duration<double>(Clock::now()-start).count();}
 double cpu_start=cpu_seconds();
 double cpu() const{double wall=elapsed();return wall>0?100.0*std::max(0.0,cpu_seconds()-cpu_start)/wall:0.0;}
 std::map<string,V> functions(){
  std::map<string,V> f;
  f["memory"]=native([](A a){arity(a,0);return integer(memory());});
  f["memory_peak"]=native([](A a){arity(a,0);return integer(peak());});
  f["memory_total"]=native([](A a){arity(a,0);return integer(physical(false));});
  f["memory_available"]=native([](A a){arity(a,0);return integer(physical(true));});
  f["elapsed"]=native([this](A a){arity(a,0);return num(elapsed());});
  f["cpu_time"]=native([](A a){arity(a,0);return num(cpu_seconds());});
  f["cpu"]=native([this](A a){arity(a,0);return num(cpu());});
  f["report"]=native([this](A a){arity(a,0);auto d=val("dct");dictput(d,text("memory"),integer(memory()));dictput(d,text("memory_peak"),integer(peak()));dictput(d,text("memory_total"),integer(physical(false)));dictput(d,text("memory_available"),integer(physical(true)));dictput(d,text("elapsed"),num(elapsed()));dictput(d,text("cpu_time"),num(cpu_seconds()));dictput(d,text("cpu"),num(cpu()));return d;});
  return f;
 }
};
}
