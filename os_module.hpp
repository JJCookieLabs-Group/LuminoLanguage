#pragma once
#ifndef _WIN32
#include <sys/utsname.h>
#include <unistd.h>
extern char **environ;
#else
#include <process.h>
#endif
inline map<string,V> os_functions(){
    map<string,V> f;
    auto add=[&](string n,size_t count,function<V(A)> fn){f[n]=native([n,count,fn](A args){if(args.size()!=count)throw Error("OS."+n+" expects "+to_string(count)+" arguments");return fn(args);});};
#ifdef _WIN32
    const string platform="Windows",sep="\\",pathsep=";";
#elif defined(__APPLE__)
    const string platform="macOS",sep="/",pathsep=":";
#else
    const string platform="Linux",sep="/",pathsep=":";
#endif
    f["name"]=text(platform=="Windows"?"nt":"posix"); f["sep"]=text(sep); f["pathsep"]=text(pathsep); f["linesep"]=text(platform=="Windows"?"\r\n":"\n");
    add("platform",0,[platform](A){return text(platform);});
    add("separator",0,[sep](A){return text(sep);});
    add("pathseparator",0,[pathsep](A){return text(pathsep);});
    add("architecture",0,[](A){
#if defined(__x86_64__) || defined(_M_X64)
        return text("x86_64");
#elif defined(__aarch64__) || defined(_M_ARM64)
        return text("arm64");
#else
        return text("unknown");
#endif
    });
    add("iswindows",0,[platform](A){return make_lumino_bool(platform=="Windows");});
    add("islinux",0,[platform](A){return make_lumino_bool(platform=="Linux");});
    add("ismacos",0,[platform](A){return make_lumino_bool(platform=="macOS");});
    add("cwd",0,[](A){return text(lpm_paths::utf8(fs::current_path()));});
    add("chdir",1,[](A a){fs::current_path(lpm_paths::from_utf8(stringval(a[0])));return val();});
    add("tempdir",0,[](A){return text(lpm_paths::utf8(fs::temp_directory_path()));});
    add("getenv",1,[](A a){auto n=stringval(a[0]);if(n.empty()||n.find('=')!=string::npos||n.find('\0')!=string::npos)throw Error("invalid environment name");auto p=getenv(n.c_str());return p?text(p):val();});
    add("hasenv",1,[](A a){auto n=stringval(a[0]);if(n.empty()||n.find('=')!=string::npos||n.find('\0')!=string::npos)throw Error("invalid environment name");return make_lumino_bool(getenv(n.c_str())!=nullptr);});
    add("home",0,[](A){
#ifdef _WIN32
        auto p=getenv("USERPROFILE");
#else
        auto p=getenv("HOME");
#endif
        if(!p||!*p)throw Error("home directory unavailable");return text(p);
    });
    add("cpucount",0,[](A){auto n=thread::hardware_concurrency();return n?integer(n):val();});
    add("pid",0,[](A){
#ifdef _WIN32
        return integer(GetCurrentProcessId());
#else
        return integer(getpid());
#endif
    });
    add("diskspace",1,[](A a){auto s=fs::space(lpm_paths::from_utf8(stringval(a[0])));auto d=val("dct");dictput(d,text("capacity"),integer(s.capacity));dictput(d,text("free"),integer(s.free));dictput(d,text("available"),integer(s.available));return d;});
    add("luminohome",0,[](A){return text(lpm_paths::utf8(lpm_paths::home()));});
    auto files=filemgr_functions();
    f["getcwd"]=f["cwd"]; f["getpid"]=f["pid"]; f["cpu_count"]=f["cpucount"];
    for(auto n:{"rmdir","rename"})f[n]=files.at(n);
    f["remove"]=files.at("delete"); f["unlink"]=f["remove"];
    add("mkdir",1,[](A a){if(!fs::create_directory(file_path(a[0])))throw Error("FileExistsError: directory exists");return val();});
    f["makedirs"]=native([](A a){if(a.empty()||a.size()>2)throw Error("OS.makedirs(path, exist_ok)");auto p=file_path(a[0]);bool ok=a.size()==2&&truth(a[1]);if(!fs::create_directories(p)&&!ok)throw Error("FileExistsError: directory exists");return val();});
    f["listdir"]=native([files](A a){if(a.empty())a={text(".")};return files.at("listdir")->fn()(a);});
    f["getenv"]=native([](A a){if(a.empty()||a.size()>2)throw Error("OS.getenv(name, default)");auto n=stringval(a[0]);if(n.empty()||n.find('=')!=string::npos||n.find('\0')!=string::npos)throw Error("invalid environment name");auto p=getenv(n.c_str());return p?text(p):(a.size()==2?a[1]:val());});
    auto envname=[](V v){auto n=stringval(v);if(n.empty()||n.find('=')!=string::npos||n.find('\0')!=string::npos)throw Error("invalid environment name");return n;};
    add("putenv",2,[envname](A a){auto n=envname(a[0]),v=stringval(a[1]);if(v.find('\0')!=string::npos)throw Error("invalid environment value");
#ifdef _WIN32
        if(_putenv_s(n.c_str(),v.c_str()))throw Error("putenv failed");
#else
        if(setenv(n.c_str(),v.c_str(),1))throw Error("putenv failed");
#endif
        return val();});
    add("unsetenv",1,[envname](A a){auto n=envname(a[0]);
#ifdef _WIN32
        if(_putenv_s(n.c_str(),""))throw Error("unsetenv failed");
#else
        if(unsetenv(n.c_str()))throw Error("unsetenv failed");
#endif
        return val();});
    add("getenviron",0,[](A){auto d=val("dct");
#ifdef _WIN32
        auto env=_environ;
#else
        auto env=::environ;
#endif
        if(env)for(auto p=env;*p;++p){string entry=*p;auto i=entry.find('=',1);if(i!=string::npos)dictput(d,text(entry.substr(0,i)),text(entry.substr(i+1)));}return d;});
    add("system",1,[](A a){auto cmd=stringval(a[0]);if(cmd.find('\0')!=string::npos)throw Error("invalid command");return integer(std::system(cmd.c_str()));});
    auto path=val("module");path->s()="OS.path";path->scope()=scope();path->ready()=true;
    auto pathadd=[&](string n,V v){declare(path->scope(),n,"any",v,true);};
    for(auto n:{"exists","isfile","isdir","islink","basename","dirname","join"})pathadd(n,files.at(n));
    pathadd("abspath",files.at("absolute"));pathadd("realpath",files.at("resolve"));pathadd("isabs",files.at("isabsolute"));pathadd("getsize",files.at("size"));pathadd("getmtime",files.at("modified"));pathadd("getatime",files.at("accessed"));
    pathadd("normpath",native([](A a){if(a.size()!=1)throw Error("normpath expects one argument");auto p=file_path(a[0]);return text(p.empty()?".":lpm_paths::utf8(p.lexically_normal().make_preferred()));}));
    pathadd("splitext",native([](A a){if(a.size()!=1)throw Error("splitext expects one argument");auto p=file_path(a[0]);auto ext=p.extension();auto stem=p;stem.replace_extension();return arr({text(lpm_paths::utf8(stem)),text(lpm_paths::utf8(ext))},"tuple");}));
    pathadd("split",native([](A a){if(a.size()!=1)throw Error("split expects one argument");auto p=file_path(a[0]);return arr({text(lpm_paths::utf8(p.parent_path())),text(lpm_paths::utf8(p.filename()))},"tuple");}));
    pathadd("expanduser",native([](A a){if(a.size()!=1)throw Error("expanduser expects one argument");auto s=stringval(a[0]);if(s=="~"||(s.size()>1&&s[0]=='~'&&(s[1]=='/'||s[1]=='\\'))){
#ifdef _WIN32
        auto h=getenv("USERPROFILE");
#else
        auto h=getenv("HOME");
#endif
        if(h&&*h)return text(string(h)+s.substr(1));}return text(s);}));
    f["environ"]=f["getenviron"]->fn()({});
    f["path"]=path;
    return f;
}
