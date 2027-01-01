#pragma once
// Persistent cache for portable LMC2, not mutable VM state.
// Module imports remain symbolic: their current files are resolved at runtime.
#include "native_integrity.hpp"
#ifndef _WIN32
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#endif
namespace adaptive_cache {
inline constexpr string_view epoch="lumino-2.6.5-alpha15-lmc2-cache1";
inline optional<fs::path> environment_path(const char* name){
#ifdef _WIN32
    wstring key(name,name+strlen(name));DWORD n=GetEnvironmentVariableW(key.c_str(),nullptr,0);
    if(!n)return {};wstring value(n,L'\0');DWORD got=GetEnvironmentVariableW(key.c_str(),value.data(),n);
    if(!got||got>=n)return {};value.resize(got);return fs::path(value);
#else
    if(auto p=getenv(name);p&&*p)return lpm_paths::from_utf8(p);
    return {};
#endif
}
inline fs::path directory(){
    if(auto p=environment_path("LUMINO_CACHE_DIR"))return fs::absolute(*p)/"adaptive-265";
#ifdef _WIN32
    if(auto p=environment_path("LOCALAPPDATA"))return *p/"Lumino"/"Cache"/"adaptive-265";
#else
    if(auto p=environment_path("XDG_CACHE_HOME"))return *p/"lumino"/"adaptive-265";
    #if defined(__APPLE__)
    if(auto p=environment_path("HOME"))return *p/"Library"/"Caches"/"Lumino"/"adaptive-265";
#else
    if(auto p=environment_path("HOME"))return *p/".cache"/"lumino"/"adaptive-265";
#endif
#endif
    throw Error("cache: no per-user cache directory");
}
inline bool protected_directory(const fs::path& p,bool create){
    error_code ec;
    if(create){
        fs::create_directories(p.parent_path(),ec);if(ec)return false;
#ifdef _WIN32
        if(!CreateDirectoryW(p.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)return false;
#else
        if(mkdir(p.c_str(),0700)!=0&&errno!=EEXIST)return false;
#endif
    }
#ifdef _WIN32
    auto a=GetFileAttributesW(p.c_str());return a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY)&&!(a&FILE_ATTRIBUTE_REPARSE_POINT);
#else
    struct stat s{};return lstat(p.c_str(),&s)==0&&S_ISDIR(s.st_mode)&&s.st_uid==geteuid()&&!(s.st_mode&0077);
#endif
}
inline optional<string> read(const fs::path& p,size_t limit){
#ifdef _WIN32
    HANDLE h=CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(h==INVALID_HANDLE_VALUE)return {};
    struct Guard{HANDLE h;~Guard(){CloseHandle(h);}} guard{h};
    BY_HANDLE_FILE_INFORMATION info{};LARGE_INTEGER n{};
    if(GetFileType(h)!=FILE_TYPE_DISK||!GetFileInformationByHandle(h,&info)||(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))||!GetFileSizeEx(h,&n)||n.QuadPart<0||uint64_t(n.QuadPart)>limit)return {};
    string data(size_t(n.QuadPart),'\0');DWORD got=0;
    if(!data.empty()&&(!ReadFile(h,data.data(),DWORD(data.size()),&got,nullptr)||got!=data.size()))return {};
#else
    int fd=open(p.c_str(),O_RDONLY|O_NOFOLLOW|O_NONBLOCK);if(fd<0)return {};
    struct Guard{int fd;~Guard(){close(fd);}} guard{fd};
    struct stat st{};if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_uid!=geteuid()||(st.st_mode&0077)||st.st_size<0||uint64_t(st.st_size)>limit)return {};
    string data(size_t(st.st_size),'\0');size_t off=0;
    while(off<data.size()){auto n=::read(fd,data.data()+off,data.size()-off);if(n<0&&errno==EINTR)continue;if(n<=0)return {};off+=size_t(n);}
#endif
    return data;
}
inline bool write_atomic(const fs::path& target,string_view data){
    // Unique private temporary file, same directory for atomic replacement.
    for(unsigned attempt=0;attempt<32;++attempt){
        auto nonce=to_string(chrono::steady_clock::now().time_since_epoch().count())+"-"+to_string(attempt);
#ifdef _WIN32
        nonce+="-"+to_string(GetCurrentProcessId());
#else
        nonce+="-"+to_string(getpid());
#endif
        auto tmp=target;tmp+=lpm_paths::from_utf8(".tmp-"+nonce);
#ifdef _WIN32
        HANDLE h=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_TEMPORARY,nullptr);
        if(h==INVALID_HANDLE_VALUE){if(GetLastError()==ERROR_FILE_EXISTS||GetLastError()==ERROR_ALREADY_EXISTS)continue;return false;}
        DWORD written=0;bool ok=WriteFile(h,data.data(),DWORD(data.size()),&written,nullptr)&&written==data.size();
        if(ok)ok=FlushFileBuffers(h)!=0;CloseHandle(h);
        if(ok)ok=MoveFileExW(tmp.c_str(),target.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
        if(!ok)DeleteFileW(tmp.c_str());return ok;
#else
        int fd=open(tmp.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0600);
        if(fd<0){if(errno==EEXIST)continue;return false;}
        bool ok=true;size_t off=0;
        while(off<data.size()){auto n=::write(fd,data.data()+off,data.size()-off);if(n<0&&errno==EINTR)continue;if(n<=0){ok=false;break;}off+=size_t(n);}
        if(ok&&fsync(fd)!=0)ok=false;if(close(fd)!=0)ok=false;
        if(ok)ok=::rename(tmp.c_str(),target.c_str())==0;
        if(!ok)unlink(tmp.c_str());return ok;
#endif
    }
    return false;
}
inline string key(const string& source){
    string input(epoch);input+="\nformat="+to_string(lmc::version);
    input+="\nlegacy="+to_string(lumino_legacy_syntax());
    // Include compilation switches, even when plans are rebuilt on load.
    for(auto name:{"LUMINO_VM","LUMINO_LVM_LOCAL","LUMINO_CLVS","LUMINO_MUTABLE_KEYS"}){
        input+='\n';input+=name;input+='=';if(auto v=getenv(name))input+=v;
    }
    input+="\ncompiler-source-sha="+native_integrity::hash256(source);
    return native_integrity::hash256(input);
}
struct Result{lvm::P program;bool hit=false;size_t bytes=0;};
template<class Compile>
Result get(const string& source,Compile&& compile){
    fs::path root,code,meta;string id;
    try{
        root=directory();if(protected_directory(root,true)){
            id=key(source);code=root/(id+".lmc");meta=root/(id+".sha256");
            auto info=read(meta,130),bytes=read(code,lmc::max_size+24);
            if(info&&bytes&&*info==id+"\n"+native_integrity::hash256(*bytes)+"\n"){
                try{return {lmc::decode(*bytes),true,bytes->size()};}catch(const Error&){}
            }
        }
    }catch(const exception&){code.clear();} // unavailable cache must not prevent source execution
    // Compile outside the cache exception handler to preserve syntax errors.
    auto program=compile();size_t size=0;
    if(!code.empty())try{
        auto bytes=lmc::encode(program);size=bytes.size();
        if(write_atomic(code,bytes))write_atomic(meta,id+"\n"+native_integrity::hash256(bytes)+"\n");
    }catch(const exception&){} // Programs too large for portable LMC run normally.
    return {std::move(program),false,size};
}
inline bool entry(string_view name){
    if(name.size()!=68&&name.size()!=71)return false;
    return all_of(name.begin(),name.begin()+64,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');})&&(name.substr(64)==".lmc"||name.substr(64)==".sha256");
}
inline void info(bool clear){
    auto p=directory();uint64_t count=0,total=0;error_code ec;
    if(fs::exists(p,ec)){
        if(!protected_directory(p,false))throw Error("cache: directory is not private");
        for(const auto& item:fs::directory_iterator(p)){
            if(!entry(lpm_paths::utf8(item.path().filename())))continue;
            auto st=item.symlink_status(ec);if(ec||!fs::is_regular_file(st))continue;
#ifdef _WIN32
            auto attrs=GetFileAttributesW(item.path().c_str());if(attrs==INVALID_FILE_ATTRIBUTES||(attrs&FILE_ATTRIBUTE_REPARSE_POINT))continue;
#endif
            if(clear){if(fs::remove(item.path(),ec)&&!ec)++count;}
            else if(item.path().extension()==".lmc"){auto n=item.file_size(ec);if(!ec){++count;total+=n;}}
        }
    }
    if(clear)cout<<"Cache files removed: "<<count<<"\n";
    else cout<<"Cache directory: "<<lpm_paths::utf8(p)<<"\nCache entries: "<<count<<"\nBytecode bytes: "<<total<<"\n";
}
}
