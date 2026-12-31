#pragma once
#if defined(__EMSCRIPTEN__)
#elif defined(_WIN32)
#include <bcrypt.h>
#if defined(LUMINO_RUNTIME_ONLY)
#include "native_integrity.hpp"
#endif
#else
#if defined(__APPLE__)
#include <stdlib.h>
#else
#include <sys/random.h>
#endif
#include <sys/file.h>
#include <sys/stat.h>
#endif
namespace systcm_util {
using systcm_process::Clock;
constexpr size_t max_random=1024*1024;
constexpr size_t max_write=16*1024*1024;
inline void native_only(){
#ifdef __EMSCRIPTEN__
    throw Error("systcm: native system operation unavailable in browser");
#endif
}
inline std::vector<unsigned char> secure(size_t n){
    native_only();if(n>max_random)throw Error("systcm: random request exceeds 1 MiB");
    std::vector<unsigned char> b(n);
#if defined(_WIN32) && !defined(__EMSCRIPTEN__)
    if(n){
#if defined(LUMINO_RUNTIME_ONLY)
        static auto generate=native_integrity::bcrypt_symbol<decltype(&BCryptGenRandom)>("BCryptGenRandom");
#else
        auto generate=&BCryptGenRandom;
#endif
        if(generate(nullptr,b.data(),static_cast<ULONG>(n),BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0)throw Error("systcm: operating-system random generator failed");
    }
#elif defined(__APPLE__)
    if(n)arc4random_buf(b.data(),n);
#elif !defined(__EMSCRIPTEN__)
    size_t i=0;while(i<n){auto got=getrandom(b.data()+i,n-i,0);if(got<0){if(errno==EINTR)continue;throw Error("systcm: operating-system random generator failed");}if(!got)throw Error("systcm: empty random response");i+=static_cast<size_t>(got);}
#endif
    return b;
}
inline std::string hex(const std::vector<unsigned char>& b){
    constexpr char digits[]="0123456789abcdef";std::string s;s.reserve(b.size()*2);
    for(auto x:b){s.push_back(digits[x>>4]);s.push_back(digits[x&15]);}return s;
}
inline std::string uuid(){
    auto b=secure(16);b[6]=(b[6]&15)|0x40;b[8]=(b[8]&63)|0x80;auto s=hex(b);
    return s.substr(0,8)+"-"+s.substr(8,4)+"-"+s.substr(12,4)+"-"+s.substr(16,4)+"-"+s.substr(20);
}
inline V secure_int(V low,V high){
    auto lo=asint(low),hi=asint(high);
    if(lo>hi||lo<LLONG_MIN||hi>LLONG_MAX)throw Error("systcm: secureInt bounds must be ordered signed 64-bit integers");
    cpp_int span=hi-lo+1,range=cpp_int(1)<<64,limit=(range/span)*span;
    while(true){auto b=secure(8);uint64_t raw=0;for(auto x:b)raw=(raw<<8)|x;cpp_int n=raw;if(n<limit)return integer(lo+n%span);}
}
inline fs::path path(V v){
    auto s=stringval(v);if(s.empty()||s.find('\0')!=std::string::npos)throw Error("systcm: invalid path");
    // Resolve .. through the actual filesystem, not lexically before symlinks.
    return fs::absolute(lpm_paths::from_utf8(s));
}
inline std::vector<unsigned char> data(V v){
    if(v->type_id==LVSId::String){auto s=stringval(v);if(s.size()>max_write)throw Error("systcm: atomic write exceeds 16 MiB");return {s.begin(),s.end()};}
    return systcm_memory::bytes(v);
}
struct TempFile {
    fs::path p;bool committed=false;
    ~TempFile(){if(!committed){std::error_code ec;fs::remove(p,ec);}}
};
struct WriteResult{size_t bytes;bool directory_synced;};
inline WriteResult atomic_write(const fs::path& dest,const std::vector<unsigned char>& b){
    native_only();
    auto parent=dest.parent_path();if(!fs::is_directory(parent))throw Error("systcm: parent directory does not exist");
#if defined(_WIN32) && !defined(__EMSCRIPTEN__)
    DWORD a=GetFileAttributesW(dest.c_str());
    if(a!=INVALID_FILE_ATTRIBUTES&&(a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))throw Error("systcm: atomic write requires a regular destination");
    TempFile temp{parent/lpm_paths::from_utf8(".systcm-"+hex(secure(12))+".tmp")};
    systcm_process::Handle fd(CreateFileW(temp.p.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
    if(!fd.valid()){temp.committed=true;systcm_process::winfail("create atomic temporary file");}
    size_t i=0;while(i<b.size()){DWORD wrote=0;DWORD chunk=static_cast<DWORD>(std::min<size_t>(b.size()-i,65536));if(!WriteFile(fd.value,b.data()+i,chunk,&wrote,nullptr)||!wrote)systcm_process::winfail("write atomic temporary file");i+=wrote;}
    if(!FlushFileBuffers(fd.value))systcm_process::winfail("flush atomic temporary file");fd.close();
    if(!MoveFileExW(temp.p.c_str(),dest.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))systcm_process::winfail("replace destination");
    temp.committed=true;return {b.size(),false};
#elif !defined(__EMSCRIPTEN__)
    systcm_process::FD dir(open(parent.c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC));
    if(dir.value<0)systcm_process::posixfail("open parent",errno);
    auto name=dest.filename().string();if(name.empty()||name=="."||name=="..")throw Error("systcm: invalid destination");
    struct stat st{};mode_t mode=0600;
    if(fstatat(dir.value,name.c_str(),&st,AT_SYMLINK_NOFOLLOW)==0){if(!S_ISREG(st.st_mode))throw Error("systcm: atomic write requires a regular destination");mode=st.st_mode&0777;}
    else if(errno!=ENOENT)systcm_process::posixfail("stat destination",errno);
    std::string tmp=".systcm-"+hex(secure(12))+".tmp";
    struct Guard{int dir;std::string name;bool commit=false;~Guard(){if(!commit)unlinkat(dir,name.c_str(),0);}}temp{dir.value,tmp};
    systcm_process::FD fd(openat(dir.value,tmp.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC|O_NOFOLLOW,0600));
    if(fd.value<0){temp.commit=true;systcm_process::posixfail("create atomic temporary file",errno);}
    size_t i=0;while(i<b.size()){auto wrote=write(fd.value,b.data()+i,b.size()-i);if(wrote<0&&errno==EINTR)continue;if(wrote<=0)systcm_process::posixfail("write atomic temporary file",errno);i+=static_cast<size_t>(wrote);}
    if(fchmod(fd.value,mode)||fsync(fd.value))systcm_process::posixfail("sync atomic temporary file",errno);
    fd.close();
    if(renameat(dir.value,tmp.c_str(),dir.value,name.c_str()))systcm_process::posixfail("atomic replace",errno);
    temp.commit=true;
    // Do not falsely signal a failed write if the rename already committed.
    return {b.size(),fsync(dir.value)==0};
#else
    return {0,false};
#endif
}
inline void sync_file(const fs::path& p){
    native_only();
#if defined(_WIN32) && !defined(__EMSCRIPTEN__)
    systcm_process::Handle h(CreateFileW(p.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    if(!h.valid())systcm_process::winfail("open file for sync");
    BY_HANDLE_FILE_INFORMATION info{};if(!GetFileInformationByHandle(h.value,&info)||(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))throw Error("systcm: syncFile requires a regular file");
    if(!FlushFileBuffers(h.value))systcm_process::winfail("flush file");
#elif !defined(__EMSCRIPTEN__)
    systcm_process::FD f(open(p.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK));
    if(f.value<0)systcm_process::posixfail("open file for sync",errno);
    struct stat st{};if(fstat(f.value,&st)||!S_ISREG(st.st_mode))throw Error("systcm: syncFile requires a regular file");
    if(fsync(f.value))systcm_process::posixfail("sync file",errno);
#endif
}
class FileLock {
public:
#if defined(_WIN32) && !defined(__EMSCRIPTEN__)
    systcm_process::Handle h;
#elif !defined(__EMSCRIPTEN__)
    systcm_process::FD fd;
#endif
    bool acquire(const fs::path& p,long long timeout){
        native_only();auto deadline=Clock::now()+std::chrono::milliseconds(timeout);
#if defined(_WIN32) && !defined(__EMSCRIPTEN__)
        h.value=CreateFileW(p.c_str(),GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_ALWAYS,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(!h.valid())systcm_process::winfail("open lock file");
        BY_HANDLE_FILE_INFORMATION info{};if(!GetFileInformationByHandle(h.value,&info)||(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))throw Error("systcm: lockFile requires a regular file");
        OVERLAPPED ov{};
        while(true){
            if(LockFileEx(h.value,LOCKFILE_EXCLUSIVE_LOCK|LOCKFILE_FAIL_IMMEDIATELY,0,1,0,&ov))return true;
            if(GetLastError()!=ERROR_LOCK_VIOLATION)systcm_process::winfail("LockFileEx");
            if(Clock::now()>=deadline)return false;std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
#elif !defined(__EMSCRIPTEN__)
        fd.value=open(p.c_str(),O_RDWR|O_CREAT|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK,0600);
        if(fd.value<0)systcm_process::posixfail("open lock file",errno);
        struct stat st{};if(fstat(fd.value,&st)||!S_ISREG(st.st_mode))throw Error("systcm: lockFile requires a regular file");
        while(true){
            if(flock(fd.value,LOCK_EX|LOCK_NB)==0)return true;
            if(errno!=EINTR&&errno!=EWOULDBLOCK&&errno!=EAGAIN)systcm_process::posixfail("flock",errno);
            if(Clock::now()>=deadline)return false;std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
#else
        return false;
#endif
    }
};
class Locks {
    std::mutex mutex;std::map<long long,std::unique_ptr<FileLock>> held;long long next=1;
public:
    V acquire(const fs::path& p,long long timeout){
        if(timeout<0||timeout>600000)throw Error("systcm: lock timeout must be 0..600000 ms");
        {std::lock_guard g(mutex);if(held.size()>=64)throw Error("systcm: too many held file locks");}
        auto l=std::make_unique<FileLock>();
        if(!l->acquire(p,timeout))return val();
        std::lock_guard g(mutex);
        if(held.size()>=64||next==LLONG_MAX)throw Error("systcm: file lock limit");
        auto id=next++;held.emplace(id,std::move(l));return integer(id);
    }
    void release(long long n){std::lock_guard g(mutex);if(!held.erase(n))throw Error("systcm: unknown file lock");}
    size_t count(){std::lock_guard g(mutex);return held.size();}
};
inline V which(const std::string& n){
    native_only();systcm_process::validate(n);
#if defined(_WIN32) && !defined(__EMSCRIPTEN__)
    try{
        auto p=fs::path(systcm_process::program_path(systcm_process::wide(n)));
        if(!fs::is_regular_file(p))return val();return text(lpm_paths::utf8(fs::absolute(p)));
    }catch(const std::exception&){return val();}
#elif !defined(__EMSCRIPTEN__)
    auto check=[&](fs::path p)->V{std::error_code ec;if(access(p.c_str(),X_OK)==0&&fs::is_regular_file(p,ec))return text(lpm_paths::utf8(fs::absolute(p)));return val();};
    if(n.find('/')!=std::string::npos)return check(lpm_paths::from_utf8(n));
    auto env=std::getenv("PATH");if(!env)return val();std::string paths(env);size_t i=0;
    while(i<=paths.size()){auto j=paths.find(':',i);if(j==std::string::npos)j=paths.size();auto dir=paths.substr(i,j-i);if(dir.empty())dir=".";auto r=check(lpm_paths::from_utf8(dir)/lpm_paths::from_utf8(n));if(r->k()!="void")return r;i=j+1;}
#endif
    return val();
}
template<class F> inline V wrap(F fn){try{return fn();}catch(const std::exception&e){throw Error("systcm: "+string(e.what()));}}
inline void add_functions(map<string,V>& f){
    using systcm_memory::count;using systcm_memory::size_arg;
    f["secureBytes"]=native([](A a){count(a,1,"secureBytes");return packed_bytes(secure(size_arg(a[0],"length",max_random)));});
    f["secureHex"]=native([](A a){count(a,1,"secureHex");return text(hex(secure(size_arg(a[0],"length",max_random))));});
    f["secureInt"]=native([](A a){count(a,2,"secureInt");return secure_int(a[0],a[1]);});
    f["uuid4"]=native([](A a){count(a,0,"uuid4");return text(uuid());});
    f["which"]=native([](A a){count(a,1,"which");return wrap([&]{return which(stringval(a[0]));});});
    f["atomicWrite"]=native([](A a){count(a,2,"atomicWrite");return wrap([&]{auto r=atomic_write(path(a[0]),data(a[1]));auto d=val("dct");dictput(d,text("bytes"),integer(r.bytes));dictput(d,text("committed"),make_lumino_bool(true));dictput(d,text("directory_synced"),make_lumino_bool(r.directory_synced));return d;});});
    f["syncFile"]=native([](A a){count(a,1,"syncFile");return wrap([&]{sync_file(path(a[0]));return val();});});
    auto locks=make_shared<Locks>();
    f["lockFile"]=native([locks](A a){if(a.empty()||a.size()>2)throw Error("systcm.lockFile(path, timeout_ms=0)");return wrap([&]{return locks->acquire(path(a[0]),a.size()==2?small(a[1]):0);});});
    f["unlockFile"]=native([locks](A a){count(a,1,"unlockFile");locks->release(small(a[0]));return val();});
    f["lockCount"]=native([locks](A a){count(a,0,"lockCount");return integer(locks->count());});
}
}
