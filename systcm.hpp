#pragma once
#include "systcm_process.hpp"
#include "systcm_memory.hpp"
#include "systcm_jobs.hpp"
#include "systcm_util.hpp"
namespace systcm_impl {
inline void arity(const A& a,size_t lo,size_t hi,const char* name){if(a.size()<lo||a.size()>hi)throw Error(std::string("systcm.")+name+": incorrect number of arguments");}
inline V box(const systcm_process::Result& r){
    auto d=val("dct");
    dictput(d,text("code"),integer(r.code));
    dictput(d,text("stdout"),text(r.out));
    dictput(d,text("stderr"),text(r.err));
    dictput(d,text("timed_out"),make_lumino_bool(r.timed_out));
    dictput(d,text("cancelled"),make_lumino_bool(r.cancelled));
    dictput(d,text("truncated"),make_lumino_bool(r.out_truncated||r.err_truncated));
    dictput(d,text("stdout_truncated"),make_lumino_bool(r.out_truncated));
    dictput(d,text("stderr_truncated"),make_lumino_bool(r.err_truncated));
    dictput(d,text("elapsed_ms"),num(r.elapsed_ms));
    return d;
}
inline std::vector<std::string> arguments(V v){
    if(v->type_id!=LVSId::List&&v->type_id!=LVSId::Tuple)throw Error("systcm.exec: arguments must be a list or tuple of strings");
    if(clvs_collection_size(v)>4096)throw Error("systcm.exec: too many arguments");
    std::vector<std::string> a;for(auto& x:clvs_sequence(v))a.push_back(stringval(x));return a;
}
inline systcm_jobs::Request request(A a,bool shell){
    arity(a,shell?1:2,shell?3:4,shell?"run":"exec");
    size_t idx=shell?1:2;auto r=systcm_jobs::Request{};
    r.shell=shell;r.program=stringval(a[0]);
    if(!shell)r.args=arguments(a[1]);
    r.timeout=a.size()>idx?small(a[idx]):30000;
    r.cwd=a.size()>idx+1?stringval(a[idx+1]):"";
    if(r.timeout<1||r.timeout>systcm_process::max_timeout_ms)throw Error("systcm: timeout must be 1..600000 milliseconds");
    return r;
}
inline systcm_process::Result call(A a,bool shell){
    auto r=request(std::move(a),shell);
    try{return systcm_process::run(r.program,r.args,r.timeout,r.cwd,r.shell);}
    catch(const std::exception& e){throw Error("systcm: "+std::string(e.what()));}
}
}
inline map<string,V> systcm_functions(){
    using namespace systcm_impl;
    map<string,V> f;
    f["run"]=native([](A a){return box(call(std::move(a),true));});
    f["shell"]=f["run"];f["cmd"]=f["run"];
    f["exec"]=native([](A a){return box(call(std::move(a),false));});
    f["execute"]=f["exec"];
    f["system"]=native([](A a){auto r=call(std::move(a),true);std::lock_guard<std::mutex> lock(multitasks_impl::console_mutex);std::cout<<r.out<<std::flush;std::cerr<<r.err<<std::flush;return integer(r.code);});
    f["available"]=native([](A a){arity(a,0,0,"available");
#ifdef __EMSCRIPTEN__
        return make_lumino_bool(false);
#else
        return make_lumino_bool(true);
#endif
    });
    auto jobs=make_shared<systcm_jobs::Jobs>();
    f["spawn"]=native([jobs](A a){return jobs->spawn(request(std::move(a),false));});
    f["spawnShell"]=native([jobs](A a){return jobs->spawn(request(std::move(a),true));});
    f["poll"]=native([jobs](A a){arity(a,1,1,"poll");return jobs->find(small(a[0]))->poll();});
    f["wait"]=native([jobs](A a){arity(a,1,1,"wait");return box(jobs->find(small(a[0]))->wait());});
    f["cancel"]=native([jobs](A a){arity(a,1,1,"cancel");return make_lumino_bool(jobs->find(small(a[0]))->cancel());});
    f["release"]=native([jobs](A a){arity(a,1,1,"release");jobs->release(small(a[0]));return val();});
    f["jobCount"]=native([jobs](A a){arity(a,0,0,"jobCount");return integer(jobs->count());});
    f["pid"]=native([](A a){arity(a,0,0,"pid");
#ifdef __EMSCRIPTEN__
        throw Error("systcm: process id unavailable in browser");return val();
#elif defined(_WIN32)
        return integer(GetCurrentProcessId());
#else
        return integer(getpid());
#endif
    });
    systcm_memory::add_functions(f);
    systcm_util::add_functions(f);
    return f;
}
