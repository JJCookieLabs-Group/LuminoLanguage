#pragma once
#include <condition_variable>
namespace systcm_jobs {
struct Request {
    std::string program,cwd;
    std::vector<std::string> args;
    long long timeout=30000;
    bool shell=false;
};
struct Job {
    std::atomic<bool> cancelled{false};
    std::mutex lock;
    std::condition_variable cv;
    std::thread worker;
    bool done=false;
    std::string failure;
    systcm_process::Result result;
    ~Job(){cancelled.store(true);if(worker.joinable())worker.join();}
    void start(Request request){
        worker=std::thread([this,req=std::move(request)](){
            try {
                auto r=systcm_process::run(req.program,req.args,req.timeout,req.cwd,req.shell,&cancelled);
                std::lock_guard g(lock);result=std::move(r);done=true;
            }catch(const std::exception& e){std::lock_guard g(lock);failure=e.what();done=true;}
            catch(...){std::lock_guard g(lock);failure="unknown native process error";done=true;}
            cv.notify_all();
        });
    }
    V poll(){
        std::lock_guard g(lock);
        auto d=val("dct");
        dictput(d,text("done"),make_lumino_bool(done));
        string state=!done?(cancelled.load()?"cancelling":"running"):!failure.empty()?"error":result.cancelled?"cancelled":result.timed_out?"timeout":"finished";
        dictput(d,text("state"),text(state));
        if(done){if(!failure.empty())dictput(d,text("error"),text(failure));else dictput(d,text("code"),integer(result.code));}
        return d;
    }
    bool cancel(){
        std::lock_guard g(lock);if(done)return false;return !cancelled.exchange(true);
    }
    systcm_process::Result wait(){
        std::unique_lock g(lock);cv.wait(g,[&]{return done;});
        if(!failure.empty())throw Error("systcm: "+failure);return result;
    }
    bool finished(){std::lock_guard g(lock);return done;}
};
class Jobs {
    std::mutex lock;
    std::map<long long,shared_ptr<Job>> jobs;
    long long next=1;
public:
    ~Jobs() {
        for(auto& [id,job]:jobs)job->cancelled.store(true);
        // Destructors join, after cancellation has been signaled to every job.
        jobs.clear();
    }
    V spawn(Request r){
#ifdef __EMSCRIPTEN__
        throw Error("systcm: async native processes are unavailable in the browser");
#else
        std::lock_guard g(lock);
        if(jobs.size()>=8)throw Error("systcm: maximum 8 pending process jobs; release completed jobs");
        if(next==LLONG_MAX)throw Error("systcm: job handle exhaustion");
        auto j=make_shared<Job>();auto id=next++;jobs.emplace(id,j);
        try{j->start(std::move(r));}catch(...){jobs.erase(id);throw;}
        return integer(id);
#endif
    }
    shared_ptr<Job> find(long long id){
        std::lock_guard g(lock);auto it=jobs.find(id);if(it==jobs.end())throw Error("systcm: unknown process job");return it->second;
    }
    void release(long long id){
        shared_ptr<Job> j;
        {std::lock_guard g(lock);auto it=jobs.find(id);if(it==jobs.end())throw Error("systcm: unknown process job");
        if(!it->second->finished())throw Error("systcm: cancel/wait before releasing running job");j=it->second;jobs.erase(it);}
    }
    size_t count(){std::lock_guard g(lock);return jobs.size();}
};
}
