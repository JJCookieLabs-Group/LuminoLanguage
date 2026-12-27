#pragma once
#include <filesystem>
#include <algorithm>
#include <atomic>
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#if defined(__EMSCRIPTEN__)
// Browser builds deliberately never try to spawn an operating-system process.
#elif defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
#endif
namespace systcm_process {
using Clock=std::chrono::steady_clock;
constexpr size_t max_capture=8*1024*1024;
constexpr long long max_timeout_ms=600000;
struct Result {
    long long code=0;
    bool timed_out=false,cancelled=false,out_truncated=false,err_truncated=false;
    std::string out,err;
    double elapsed_ms=0;
};
inline void validate(const std::string& p,bool allow_empty=false){
    if((p.empty()&&!allow_empty)||p.find('\0')!=std::string::npos)throw std::runtime_error("invalid empty or NUL-containing command/argument");
    if(p.size()>1024*1024)throw std::runtime_error("oversized command/argument");
}
inline void append(std::string& dst,bool& truncated,const char* data,size_t n){
    auto keep=std::min(n,max_capture-dst.size());
    dst.append(data,keep);if(keep<n)truncated=true;
}
// A capture limit is a byte limit. Avoid returning half of a UTF-8 scalar
// when a valid text stream is cut at that boundary. Other raw bytes remain
// unchanged (Linux has no mandatory encoding for stdout/stderr).
inline void trim_incomplete_utf8(std::string& s,bool truncated){
    if(!truncated||s.empty())return;
    size_t i=s.size()-1;
    while(i>0&&(static_cast<unsigned char>(s[i])&0xc0)==0x80)--i;
    unsigned c=static_cast<unsigned char>(s[i]);
    size_t width=c>=0xc2&&c<=0xdf?2:c>=0xe0&&c<=0xef?3:c>=0xf0&&c<=0xf4?4:0;
    if(width&&s.size()-i<width)s.resize(i);
}
inline void finish_capture(std::string& s,bool& truncated){
    if(s.size()>max_capture){s.resize(max_capture);truncated=true;}
    trim_incomplete_utf8(s,truncated);
}
#if defined(__EMSCRIPTEN__)
inline Result execute(const std::string&,const std::vector<std::string>&,long long,const std::string&,bool,const std::atomic<bool>*){
    throw std::runtime_error("systcm is not available in a browser");
}
#elif defined(_WIN32)
struct Handle {
    HANDLE value=nullptr;
    Handle()=default;explicit Handle(HANDLE h):value(h){}
    Handle(const Handle&)=delete;Handle& operator=(const Handle&)=delete;
    ~Handle(){close();}
    bool valid()const{return value&&value!=INVALID_HANDLE_VALUE;}
    void close(){if(valid())CloseHandle(value);value=nullptr;}
};
[[noreturn]] inline void winfail(const char* operation){
    throw std::runtime_error(std::string(operation)+" failed (Windows "+std::to_string(GetLastError())+")");
}
inline std::wstring wide(const std::string& s){
    if(s.empty())return L"";
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),nullptr,0);
    if(!n)throw std::runtime_error("invalid UTF-8 command/argument");
    std::wstring w(n,L'\0');if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),w.data(),n))winfail("UTF-8 conversion");return w;
}
inline std::wstring quote(const std::wstring& s){
    std::wstring r=L"\"";size_t slashes=0;
    for(wchar_t c:s){if(c==L'\\'){++slashes;continue;}if(c==L'"')r.append(2*slashes+1,L'\\');else r.append(slashes,L'\\');slashes=0;r+=c;}
    r.append(2*slashes,L'\\');r+=L'"';return r;
}
inline std::wstring system_shell(){
    std::wstring p(32768,L'\0');auto n=GetSystemDirectoryW(p.data(),static_cast<UINT>(p.size()));if(!n||n>=p.size())winfail("GetSystemDirectory");
    p.resize(n);return p+L"\\cmd.exe";
}
inline std::wstring program_path(const std::wstring& p,const std::wstring& cwd=L""){
    namespace fs=std::filesystem;
    const fs::path name(p);
    if(!cwd.empty()){
        const auto base=fs::absolute(fs::path(cwd));
        if(name.is_absolute())return name.wstring();
        if(name.has_root_name())throw std::runtime_error("drive-relative executable path is ambiguous with cwd");
        if(name.has_parent_path()||name.has_root_directory())return (base/name).wstring();
        // Search PATH relative to the child's requested directory, never
        // implicitly the parent's working directory.
        DWORD n=GetEnvironmentVariableW(L"PATH",nullptr,0);
        std::wstring paths(n,L'\0');
        if(n){DWORD got=GetEnvironmentVariableW(L"PATH",paths.data(),n);if(got>=n)throw std::runtime_error("PATH changed during executable lookup");paths.resize(got);}
        if(n){
            for(size_t i=0;i<=paths.size();){
                auto j=paths.find(L';',i);if(j==std::wstring::npos)j=paths.size();
                auto part=paths.substr(i,j-i);if(part.size()>=2&&part.front()==L'"'&&part.back()==L'"')part=part.substr(1,part.size()-2);
                fs::path dir(part);
                // Ignore drive-relative PATH entries; resolving them would
                // depend on process-global drive working directories.
                if(!dir.has_root_name()||dir.is_absolute()){
                    auto candidate=(dir.is_absolute()?dir:base/dir)/name;
                    if(!candidate.has_extension())candidate+=L".exe";
                    std::error_code ec;if(fs::is_regular_file(candidate,ec))return candidate.wstring();
                }
                if(j==paths.size())break;i=j+1;
            }
        }
        throw std::runtime_error("executable lookup failed in child PATH");
    }
    if(name.has_parent_path()||name.has_root_name()||name.has_root_directory())return p;
    std::wstring buf(32768,L'\0');
    DWORD n=SearchPathW(nullptr,p.c_str(),L".exe",static_cast<DWORD>(buf.size()),buf.data(),nullptr);
    if(!n||n>=buf.size())winfail("executable lookup");buf.resize(n);return buf;
}
inline void pipe_pair(Handle& rd,Handle& wr){
    SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
    if(!CreatePipe(&rd.value,&wr.value,&sa,0))winfail("CreatePipe");
    if(!SetHandleInformation(rd.value,HANDLE_FLAG_INHERIT,0))winfail("SetHandleInformation");
}
inline void drain(Handle& h,std::string& dst,bool& truncated){
    if(!h.valid())return;
    std::array<char,8192> b{};
    for(int count=0;count<32;++count){
        DWORD avail=0;
        if(!PeekNamedPipe(h.value,nullptr,0,nullptr,&avail,nullptr)){
            if(GetLastError()==ERROR_BROKEN_PIPE){h.close();return;}
            winfail("PeekNamedPipe");
        }
        if(!avail)return;
        DWORD got=0;
        if(!ReadFile(h.value,b.data(),std::min<DWORD>(avail,static_cast<DWORD>(b.size())),&got,nullptr)){
            if(GetLastError()==ERROR_BROKEN_PIPE){h.close();return;}
            winfail("ReadFile");
        }
        if(!got)return;append(dst,truncated,b.data(),got);
    }
}
inline void normalize_text(std::string& s){
    if(s.empty()||MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),nullptr,0)>0)return;
    // Console programs such as cmd.exe commonly write the OEM code page when
    // redirected. Prefer intact UTF-8; otherwise convert the OEM bytes.
    int n=MultiByteToWideChar(CP_OEMCP,0,s.data(),static_cast<int>(s.size()),nullptr,0);
    if(n<=0)return;std::wstring w(n,L'\0');
    if(!MultiByteToWideChar(CP_OEMCP,0,s.data(),static_cast<int>(s.size()),w.data(),n))return;
    int m=WideCharToMultiByte(CP_UTF8,0,w.data(),n,nullptr,0,nullptr,nullptr);
    if(m<=0)return;std::string result(m,'\0');
    if(WideCharToMultiByte(CP_UTF8,0,w.data(),n,result.data(),m,nullptr,nullptr))s=std::move(result);
}
inline Result execute(const std::string& program,const std::vector<std::string>& args,long long timeout,const std::string& cwd,bool shell,const std::atomic<bool>* cancel=nullptr){
    auto start=Clock::now();Result r;
    auto wd=wide(cwd);
    auto exe=shell?system_shell():program_path(wide(program),wd);
    std::wstring cmd=quote(exe);
    if(shell)cmd+=L" /D /S /C \""+wide(program)+L"\"";
    else for(const auto& a:args)cmd+=L" "+quote(wide(a));
    if(cmd.size()>=32767)throw std::runtime_error("Windows command line too long");
    Handle out_r,out_w,err_r,err_w,stdin_h,job,process,thread;
    pipe_pair(out_r,out_w);pipe_pair(err_r,err_w);
    SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
    stdin_h.value=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(!stdin_h.valid())winfail("open NUL");
    job.value=CreateJobObjectW(nullptr,nullptr);if(!job.valid())winfail("CreateJobObject");
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim{};lim.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if(!SetInformationJobObject(job.value,JobObjectExtendedLimitInformation,&lim,sizeof(lim)))winfail("SetInformationJobObject");
    // Restricted handle inheritance: no unrelated inheritable handles leak.
    SIZE_T size=0;InitializeProcThreadAttributeList(nullptr,1,0,&size);
    std::vector<unsigned char> storage(size);
    auto attrs=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
    if(!InitializeProcThreadAttributeList(attrs,1,0,&size))winfail("InitializeProcThreadAttributeList");
    struct AttrGuard{LPPROC_THREAD_ATTRIBUTE_LIST p;~AttrGuard(){DeleteProcThreadAttributeList(p);}}guard{attrs};
    HANDLE handles[]={stdin_h.value,out_w.value,err_w.value};
    if(!UpdateProcThreadAttribute(attrs,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,handles,sizeof(handles),nullptr,nullptr))winfail("UpdateProcThreadAttribute");
    STARTUPINFOEXW si{};si.StartupInfo.cb=sizeof(si);si.StartupInfo.dwFlags=STARTF_USESTDHANDLES;
    si.StartupInfo.hStdInput=stdin_h.value;si.StartupInfo.hStdOutput=out_w.value;si.StartupInfo.hStdError=err_w.value;si.lpAttributeList=attrs;
    PROCESS_INFORMATION pi{};
    if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,TRUE,EXTENDED_STARTUPINFO_PRESENT|CREATE_SUSPENDED|CREATE_NO_WINDOW,nullptr,wd.empty()?nullptr:wd.c_str(),&si.StartupInfo,&pi))winfail("CreateProcess");
    process.value=pi.hProcess;thread.value=pi.hThread;
    if(!AssignProcessToJobObject(job.value,process.value)){
        auto error=GetLastError();TerminateProcess(process.value,125);WaitForSingleObject(process.value,5000);SetLastError(error);winfail("AssignProcessToJobObject");
    }
    out_w.close();err_w.close();stdin_h.close();
    if(ResumeThread(thread.value)==DWORD(-1))winfail("ResumeThread");
    thread.close();
    auto deadline=start+std::chrono::milliseconds(timeout);
    while(true){
        drain(out_r,r.out,r.out_truncated);drain(err_r,r.err,r.err_truncated);
        auto state=WaitForSingleObject(process.value,0);
        if(state==WAIT_FAILED)winfail("WaitForSingleObject");
        if(state==WAIT_OBJECT_0&&!out_r.valid()&&!err_r.valid())break;
        if((cancel&&cancel->load())||Clock::now()>=deadline){
            r.cancelled=cancel&&cancel->load();r.timed_out=!r.cancelled;TerminateJobObject(job.value,r.cancelled?125:124);WaitForSingleObject(process.value,5000);
            drain(out_r,r.out,r.out_truncated);drain(err_r,r.err,r.err_truncated);break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    DWORD code=0;if(!GetExitCodeProcess(process.value,&code))winfail("GetExitCodeProcess");
    r.code=r.cancelled?125:r.timed_out?124:static_cast<long long>(code);
    finish_capture(r.out,r.out_truncated);finish_capture(r.err,r.err_truncated);
    normalize_text(r.out);normalize_text(r.err);
    // OEM -> UTF-8 conversion may grow the captured string.
    finish_capture(r.out,r.out_truncated);finish_capture(r.err,r.err_truncated);
    r.elapsed_ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
    return r;
}
#else
struct FD {
    int value=-1;
    FD()=default;explicit FD(int fd):value(fd){}
    FD(const FD&)=delete;FD& operator=(const FD&)=delete;
    ~FD(){close();}
    void close(){if(value>=0)::close(value);value=-1;}
};
[[noreturn]] inline void posixfail(const char* op,int error){throw std::runtime_error(std::string(op)+": "+std::strerror(error));}
inline void pipe_pair(FD&r,FD&w){
    int f[2];
#ifdef __APPLE__
    if(pipe(f))posixfail("pipe",errno);
    r.value=f[0];w.value=f[1];
    if(fcntl(r.value,F_SETFD,FD_CLOEXEC)<0||fcntl(w.value,F_SETFD,FD_CLOEXEC)<0)posixfail("fcntl CLOEXEC",errno);
#else
    if(pipe2(f,O_CLOEXEC))posixfail("pipe",errno);
    r.value=f[0];w.value=f[1];
#endif
    // Ensure descriptors cannot accidentally coincide with child stdio.
    for(FD* fd:{&r,&w})if(fd->value<3){int n=fcntl(fd->value,F_DUPFD_CLOEXEC,3);if(n<0)posixfail("dup",errno);fd->close();fd->value=n;}
    int flags=fcntl(r.value,F_GETFL);if(flags<0||fcntl(r.value,F_SETFL,flags|O_NONBLOCK)<0)posixfail("fcntl",errno);
}
inline void drain(FD& f,std::string& dst,bool& truncated){
    if(f.value<0)return;std::array<char,8192> b{};
    for(int k=0;k<32;++k){
        auto n=read(f.value,b.data(),b.size());
        if(n>0){append(dst,truncated,b.data(),static_cast<size_t>(n));continue;}
        if(n==0){f.close();return;}
        if(errno==EINTR)continue;
        if(errno==EAGAIN||errno==EWOULDBLOCK)return;
        posixfail("read pipe",errno);
    }
}
inline Result execute(const std::string& program,const std::vector<std::string>& args,long long timeout,const std::string& cwd,bool shell,const std::atomic<bool>* cancel=nullptr){
    auto start=Clock::now();Result r;
    std::vector<std::string> argv;
    if(shell)argv={"/bin/sh","-c",program};else{argv.push_back(program);argv.insert(argv.end(),args.begin(),args.end());}
    std::vector<char*> raw;for(auto& x:argv)raw.push_back(x.data());raw.push_back(nullptr);
    FD out_r,out_w,err_r,err_w;pipe_pair(out_r,out_w);pipe_pair(err_r,err_w);
    posix_spawn_file_actions_t actions;posix_spawnattr_t attr;
    auto check=[](int e,const char* what){if(e)posixfail(what,e);};
    check(posix_spawn_file_actions_init(&actions),"spawn actions");
    struct Actions{posix_spawn_file_actions_t*p;~Actions(){posix_spawn_file_actions_destroy(p);}} actionguard{&actions};
    check(posix_spawnattr_init(&attr),"spawn attributes");
    struct Attr{posix_spawnattr_t*p;~Attr(){posix_spawnattr_destroy(p);}} attrguard{&attr};
    check(posix_spawn_file_actions_addopen(&actions,STDIN_FILENO,"/dev/null",O_RDONLY,0),"stdin");
    check(posix_spawn_file_actions_adddup2(&actions,out_w.value,STDOUT_FILENO),"stdout");
    check(posix_spawn_file_actions_adddup2(&actions,err_w.value,STDERR_FILENO),"stderr");
    for(int fd:{out_r.value,out_w.value,err_r.value,err_w.value})check(posix_spawn_file_actions_addclose(&actions,fd),"close pipe");
#if defined(__GLIBC__)
#if __GLIBC_PREREQ(2,34)
    check(posix_spawn_file_actions_addclosefrom_np(&actions,3),"close inherited descriptors");
#endif
#endif
#if defined(__GLIBC__) || defined(__APPLE__)
    if(!cwd.empty())check(posix_spawn_file_actions_addchdir_np(&actions,cwd.c_str()),"working directory");
#else
    if(!cwd.empty())throw std::runtime_error("working directory unavailable on this platform");
#endif
    // New private process group allows timeout cleanup without touching any
    // unrelated process or the Lumino process itself.
    check(posix_spawnattr_setpgroup(&attr,0),"spawn group");
    short flags=POSIX_SPAWN_SETPGROUP;
#ifdef __APPLE__
    flags|=POSIX_SPAWN_CLOEXEC_DEFAULT;
#endif
    check(posix_spawnattr_setflags(&attr,flags),"spawn flags");
    // Darwin may resolve the executable before applying child chdir actions.
    // Preserve argv[0], and anchor explicit relative paths to the requested cwd.
    std::string executable=argv[0];
#ifdef __APPLE__
    if(!cwd.empty()&&executable.find('/')!=std::string::npos&&!std::filesystem::path(executable).is_absolute())
        executable=(std::filesystem::absolute(std::filesystem::path(cwd))/executable).string();
#endif
    pid_t pid=-1;check(posix_spawnp(&pid,executable.c_str(),&actions,&attr,raw.data(),environ),"launch");
    // Keep the leader unreaped until process-group cleanup. Its PID cannot
    // be recycled while we may still signal the owned group.
    struct Child{
        pid_t pid;bool reaped=false;
        void terminate(){if(!reaped)kill(-pid,SIGKILL);}
        int reap(){int st=0;pid_t w;do{w=waitpid(pid,&st,0);}while(w<0&&errno==EINTR);
            if(w==pid){reaped=true;return st;}
            if(w<0&&errno==ECHILD)reaped=true;
            posixfail("waitpid",errno);
        }
        ~Child(){if(!reaped){terminate();int st;while(waitpid(pid,&st,0)<0&&errno==EINTR){}}}
    }child{pid};
    out_w.close();err_w.close();
    int status=0;bool exited=false;auto deadline=start+std::chrono::milliseconds(timeout);
    while(true){
        drain(out_r,r.out,r.out_truncated);drain(err_r,r.err,r.err_truncated);
        if(!exited){
            siginfo_t info{};
            int w=waitid(P_PID,pid,&info,WEXITED|WNOHANG|WNOWAIT);
            if(w==0)exited=info.si_pid==pid;
            else if(errno!=EINTR){if(errno==ECHILD)child.reaped=true;posixfail("waitid",errno);}
        }
        if(exited&&out_r.value<0&&err_r.value<0){
            // Match Windows JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE: descendants
            // that no longer hold a capture pipe must not outlive this job.
            child.terminate();status=child.reap();break;
        }
        if((cancel&&cancel->load())||Clock::now()>=deadline){
            r.cancelled=cancel&&cancel->load();r.timed_out=!r.cancelled;
            child.terminate();status=child.reap();
            drain(out_r,r.out,r.out_truncated);drain(err_r,r.err,r.err_truncated);break;
        }
        pollfd fds[]={{out_r.value,POLLIN|POLLHUP,0},{err_r.value,POLLIN|POLLHUP,0}};
        int rc=poll(fds,2,2);
        if(rc<0&&errno!=EINTR)posixfail("poll",errno);
    }
    finish_capture(r.out,r.out_truncated);finish_capture(r.err,r.err_truncated);
    r.code=r.cancelled?125:r.timed_out?124:WIFEXITED(status)?WEXITSTATUS(status):WIFSIGNALED(status)?128+WTERMSIG(status):125;
    r.elapsed_ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
    return r;
}
#endif
inline Result run(const std::string& program,const std::vector<std::string>& args,long long timeout,const std::string& cwd,bool shell,const std::atomic<bool>* cancel=nullptr){
    validate(program);validate(cwd,true);
    if(timeout<1||timeout>max_timeout_ms)throw std::runtime_error("timeout must be 1..600000 milliseconds");
    if(args.size()>4096)throw std::runtime_error("too many arguments");
    size_t size=program.size()+cwd.size();for(const auto&a:args){validate(a,true);size+=a.size();if(size>1024*1024)throw std::runtime_error("argument list too large");}
    if(cancel&&cancel->load()){Result r;r.cancelled=true;r.code=125;return r;}
    return execute(program,args,timeout,cwd,shell,cancel);
}
}
