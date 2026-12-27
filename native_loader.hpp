#pragma once
#include "native_module.hpp"
#include "native_integrity.hpp"
#ifndef _WIN32
#include <dlfcn.h>
#endif
inline fs::path native_package_path(const string& n){
    if(!regex_match(n,regex("[A-Za-z][A-Za-z0-9_]{0,63}")))throw Error("invalid native module name");
#ifdef _WIN32
    return lpm_paths::external()/n/(n+".dll");
#elif defined(__APPLE__)
    return lpm_paths::external()/n/(n+".dylib");
#else
    return lpm_paths::external()/n/(n+".so");
#endif
}
inline shared_ptr<NativeModule> open_native(const string& name,const fs::path& path,const NativeHost& host){
    if(fs::is_symlink(path)||fs::is_symlink(path.parent_path()))throw Error("symlink native module refused");
    if(native_integrity::read_binary(path.parent_path()/"native.sha256")!=native_integrity::hash256(native_integrity::read_binary(path))+"\n")throw Error("native module integrity mismatch: "+name);
    // Never unload a loaded library while values/callbacks from it may survive.
#ifdef _WIN32
    auto lib=LoadLibraryExW(fs::absolute(path).c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_APPLICATION_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!lib)throw Error("cannot load native module "+name+": "+to_string(GetLastError()));
    auto sym=[lib](const char* n){return GetProcAddress(lib,n);};
#else
    auto lib=dlopen(fs::absolute(path).c_str(),RTLD_NOW|RTLD_LOCAL);
    if(!lib)throw Error(string("cannot load native module: ")+dlerror());
    auto sym=[lib](const char* n){return dlsym(lib,n);};
#endif
    using Query=const char*(*)();using Open=NativeModule*(*)(const NativeHost*);using Close=void(*)(NativeModule*);
    auto abi=reinterpret_cast<Query>(sym("lumino_native_abi"));auto id=reinterpret_cast<Query>(sym("lumino_native_name"));
    auto open=reinterpret_cast<Open>(sym("lumino_native_open"));auto close=reinterpret_cast<Close>(sym("lumino_native_close"));
    if(!abi||!id||!open||!close||!abi()||!id()||string(abi())!=native_abi()||string(id())!=name)throw Error("native module ABI or identity mismatch: "+name);
    auto module=open(&host);if(!module)throw Error("native module initialization failed");return shared_ptr<NativeModule>(module,close);
}
