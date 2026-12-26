#pragma once
#include "systcm_process.hpp"
namespace systcm_impl {
inline void arity(const A& a,size_t lo,size_t hi,const char* name){if(a.size()<lo||a.size()>hi)throw Error(std::string("systcm.")+name+": incorrect number of arguments");}
inline V box(const systcm_process::Result& r){
    auto d=val("dct");
    dictput(d,text("code"),integer(r.code));
    dictput(d,text("stdout"),text(r.out));
    dictput(d,text("stderr"),text(r.err));
    dictput(d,text("timed_out"),make_lumino_bool(r.timed_out));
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
inline systcm_process::Result call(A a,bool shell){
    arity(a,shell?1:2,shell?3:4,shell?"run":"exec");
    size_t idx=shell?1:2;
    auto timeout=a.size()>idx?small(a[idx]):30000;
    auto cwd=a.size()>idx+1?stringval(a[idx+1]):"";
    try{return systcm_process::run(stringval(a[0]),shell?std::vector<std::string>{}:arguments(a[1]),timeout,cwd,shell);}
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
    return f;
}
