#pragma once
#include "bytecode.hpp"
#include <iostream>
#include <unordered_map>
#include <unordered_set>
#include <random>
#include <optional>
#include <filesystem>
#include <functional>
#include <cctype>
#include <fstream>
#include <chrono>
#include <thread>
#include <ctime>

struct vm {
    using Vars=std::unordered_map<std::string,Value>;
    using Path=std::filesystem::path;
    std::function<Program(const Path&)> source_loader;
    Path directory=std::filesystem::current_path();
    std::unordered_set<std::string> modules,loading;
    std::unordered_map<std::string,Vars> exports;
    std::unordered_map<std::string,Vars> module_cache;
    std::unordered_map<std::string,std::string> alias_paths;
    struct Handler {size_t start,catch_ip,end;std::vector<Value> stack;};
    struct Iter {Value::Array values;size_t next=0,end=0;};
    struct Web {size_t start,end;std::string tag;};
    struct Frame {
        size_t return_ip=0,base=0;
        std::unordered_map<std::string,Value> vars;
        std::vector<Value> args;
        std::shared_ptr<const Program> program;
        Path dir;
        std::vector<Handler> handlers;
        std::unordered_map<size_t,Iter> iterators;
        std::vector<Web> web;
    };

    // Load bytecode once, then run a simple opcode switch.
    int exec(const Bytes& bytes) {
        try {
            return run(decode(bytes),nullptr,directory);
        } catch(const std::exception& e) {
            std::cerr<<"LMCX Error: "<<e.what()<<'\n';
            return 1;
        }
    }

    int run(const Program& code,Vars* result=nullptr,Path dir=std::filesystem::current_path()) {
        std::vector<Value> pub;
        std::vector<Frame> frames(1);
        frames.back().program=std::make_shared<const Program>(code);
        frames.back().dir=std::move(dir);
        size_t ip=0;
        std::optional<std::mt19937_64> rng;
        auto random_engine=[&]() -> std::mt19937_64& {
            if(!rng)rng.emplace(std::random_device{}());
            return *rng;
        };

        auto need=[&](size_t n){
            if(n>pub.size()-frames.back().base)
                throw std::runtime_error("Stack underflow");
        };
        auto pop=[&](){
            need(1);Value v=std::move(pub.back());pub.pop_back();return v;
        };
        auto take=[&](size_t n){
            need(n);std::vector<Value> result;
            result.reserve(n);auto begin=pub.end()-n;
            for(auto it=begin;it!=pub.end();++it)result.push_back(std::move(*it));
            pub.erase(begin,pub.end());return result;
        };
        auto index=[](const Value& key,size_t size){
            auto n=key.integer();
            if(n<0||uint64_t(n)>=size)throw std::runtime_error("Index out of range");
            return size_t(n);
        };

        auto close_web=[&](Frame& f){while(!f.web.empty()){std::cout<<"</"<<f.web.back().tag<<">";f.web.pop_back();}};
        auto check_native=[&](const std::string& module,const std::string& member){
            if(module=="math")return member=="sqrt"||member=="sin"||member=="cos"||member=="tan"||member=="abs"||member=="pow"||member=="log"||member=="exp"||member=="floor"||member=="ceil"||member=="init";
            if(module=="random")return member=="randint"||member=="random"||member=="seed"||member=="uniform"||member=="choice"||member=="init";
            if(module=="time")return member=="time"||member=="start"||member=="end"||member=="sleep"||member=="wait"||member=="date"||member=="datetime"||member=="init";
            if(module=="Console")return member=="print"||member=="println"||member=="input"||member=="input_int"||member=="readln"||member=="init";
            return false;
        };
        auto native_ref=[](const std::string& name){
            auto f=std::make_shared<Callable>();f->native=name;return Value(f);
        };
        auto find_callable=[&](const std::string& name)->std::shared_ptr<Callable>{
            auto& vars=frames.back().vars;
            auto dot=name.find('.');
            if(dot==std::string::npos){
                auto it=vars.find(name);if(it==vars.end())return nullptr;
                if(auto f=std::get_if<std::shared_ptr<Callable>>(&it->second.data))return *f;
            }else{
                auto mod=exports.find(name.substr(0,dot));
                if(mod!=exports.end()){
                    auto it=mod->second.find(name.substr(dot+1));
                    if(it==mod->second.end())throw std::runtime_error("Unknown module member: "+name);
                    if(auto f=std::get_if<std::shared_ptr<Callable>>(&it->second.data))return *f;
                    throw std::runtime_error("Module member is not callable: "+name);
                }
            }
            return nullptr;
        };
        auto enter=[&](const std::shared_ptr<Callable>& f,std::vector<Value> args){
            if(!f||!f->program||args.size()!=f->arity)throw std::runtime_error("Invalid function arity");
            if(frames.size()>=1024)throw std::runtime_error("Call stack overflow");
            Frame next;next.return_ip=ip;next.base=pub.size();next.args=std::move(args);next.program=f->program;next.dir=f->directory;
            next.vars.insert(f->captures.begin(),f->captures.end());
            if(!f->name.empty())next.vars[f->name]=Value(f);
            ip=f->target;frames.push_back(std::move(next));
        };
        auto make_function=[&](const Instruction& i,bool capture){
            auto f=std::make_shared<Callable>();f->target=i.target;f->arity=i.count;f->program=frames.back().program;f->directory=frames.back().dir.string();
            if(capture)f->captures.insert(frames.back().vars.begin(),frames.back().vars.end());
            return f;
        };
        auto load_module=[&](std::string name){
            if(name=="Console"||name=="math"||name=="random"||name=="time"){modules.insert(name);return;}
            Path p=name;
            if(p.is_relative())p=frames.back().dir/p;
            if(!p.has_extension()){
                auto a=Path(p).replace_extension(".lasm"),old=Path(p).replace_extension(".lma"),cs=Path(p).replace_extension(".lmcs"),b=Path(p).replace_extension(".lmcx");
                p=std::filesystem::exists(a)?a:std::filesystem::exists(old)?old:std::filesystem::exists(cs)?cs:b;
            }
            p=std::filesystem::weakly_canonical(p);
            auto key=p.string(),alias=p.stem().string();
            if(modules.count(alias))throw std::runtime_error("Module alias conflicts with native module: "+alias);
            if(alias_paths.count(alias)&&alias_paths.at(alias)!=key)throw std::runtime_error("Module alias conflict: "+alias);
            if(module_cache.count(key)){exports[alias]=module_cache.at(key);alias_paths[alias]=key;return;}
            if(loading.size()>=64||!loading.insert(key).second)throw std::runtime_error("Circular/deep module import: "+name);
            try {
                Program m;
                if((p.extension()==".lasm"||p.extension()==".lma"||p.extension()==".lmcs")&&source_loader)m=source_loader(p);
                else if(p.extension()==".lmcx"){
                    std::ifstream in(p,std::ios::binary);
                    if(!in)throw std::runtime_error("Cannot open module: "+key);
                    Bytes bytes((std::istreambuf_iterator<char>(in)),{});m=decode(bytes);
                }else throw std::runtime_error("Expected .lasm or .lmcx module");
                Vars out;int status=run(m,&out,p.parent_path());
                if(status!=0)throw std::runtime_error("Module initialization failed: "+alias);
                module_cache[key]=out;exports[alias]=std::move(out);alias_paths[alias]=key;loading.erase(key);
            }catch(...){loading.erase(key);throw;}
        };
        while(ip<frames.back().program->size()) {
            auto& frame=frames.back();
            while(!frame.web.empty()&&(ip>=frame.web.back().end||ip<frame.web.back().start)){std::cout<<"</"<<frame.web.back().tag<<">";frame.web.pop_back();}
            while(!frame.handlers.empty()&&(ip>=frame.handlers.back().catch_ip||ip<frame.handlers.back().start))frame.handlers.pop_back();
            for(auto it=frame.iterators.begin();it!=frame.iterators.end();)if(ip<it->first||ip>=it->second.end)it=frame.iterators.erase(it);else ++it;
            auto current=ip;const auto& i=(*frame.program)[ip++];
            try {
            switch(i.op) {
                case Opcode::Const:
                    pub.push_back(i.value);
                    break;

                case Opcode::Load: {
                    auto& vars=frames.back().vars;
                    auto it=vars.find(i.text);
                    if(it==vars.end())throw std::runtime_error("Undefined variable: "+i.text);
                    pub.push_back(it->second);
                    break;
                }

                case Opcode::Store:
                case Opcode::Declare: {
                    need(1);
                    auto& vars=frames.back().vars;
                    if(i.op==Opcode::Declare&&vars.count(i.text))
                        throw std::runtime_error("Variable already declared: "+i.text);
                    vars[i.text]=pub.back(); // STORE TOP: keep the original value
                    break;
                }

                case Opcode::Unary: {
                    auto a=pop();pub.push_back(unary(i.text,a));break;
                }
                case Opcode::Binary: {
                    auto b=pop(),a=pop();pub.push_back(binary(i.text,a,b));break;
                }
                case Opcode::Truth: {
                    auto a=pop();pub.emplace_back(a.truth());break;
                }
                case Opcode::Jump:
                    ip=i.target;break;
                case Opcode::JumpFalse:
                    need(1);if(!pub.back().truth())ip=i.target;break;
                case Opcode::JumpTrue:
                    need(1);if(pub.back().truth())ip=i.target;break;
                case Opcode::Pop:
                    pop();break;

                case Opcode::Format: {
                    std::string s;for(const auto& v:take(i.count))s+=v.str();
                    pub.emplace_back(std::move(s));break;
                }
                case Opcode::List:
                case Opcode::Tuple:
                case Opcode::ArgPack:
                case Opcode::Set: {
                    auto a=take(i.count);
                    auto kind=i.op==Opcode::Tuple?Value::Kind::Tuple:
                              i.op==Opcode::Set?Value::Kind::Set:Value::Kind::List;
                    if(kind==Value::Kind::Set){
                        Value::Array unique;
                        for(auto& x:a)if(std::find(unique.begin(),unique.end(),x)==unique.end())
                            unique.push_back(std::move(x));
                        a=std::move(unique);
                    }
                    pub.emplace_back(std::move(a),kind);break;
                }

                case Opcode::Dict: {
                    if(i.count>LIMIT/2)throw std::runtime_error("Dictionary too large");
                    auto a=take(size_t(i.count)*2);Value::Dict d;
                    for(size_t j=0;j<a.size();j+=2)d[a[j].text()]=std::move(a[j+1]);
                    pub.emplace_back(std::move(d));break;
                }

                case Opcode::GetIndex: {
                    auto key=pop(),obj=pop();
                    if(auto a=std::get_if<Value::Array>(&obj.data)){
                        if(obj.kind==Value::Kind::Set)throw std::runtime_error("Set is not indexable");
                        pub.push_back(a->at(index(key,a->size())));
                    }
                    else if(auto d=std::get_if<Value::Dict>(&obj.data))pub.push_back(d->at(key.text()));
                    else if(auto s=std::get_if<std::string>(&obj.data))pub.emplace_back(s->substr(index(key,s->size()),1));
                    else throw std::runtime_error("Not indexable");
                    break;
                }

                case Opcode::SetIndex: {
                    auto val=pop(),key=pop(),obj=pop();
                    if(auto a=std::get_if<Value::Array>(&obj.data)){
                        if(obj.kind!=Value::Kind::List)throw std::runtime_error("Only lists are mutable");
                        a->at(index(key,a->size()))=std::move(val);
                    }
                    else if(auto d=std::get_if<Value::Dict>(&obj.data))(*d)[key.text()]=std::move(val);
                    else throw std::runtime_error("Not mutable");
                    pub.push_back(std::move(obj));break;
                }

                case Opcode::GetAttr: {
                    auto obj=pop();pub.push_back(std::get<Value::Dict>(obj.data).at(i.text));break;
                }
                case Opcode::SetAttr: {
                    auto val=pop(),obj=pop();std::get<Value::Dict>(obj.data)[i.text]=std::move(val);
                    pub.push_back(std::move(obj));break;
                }
                case Opcode::Slice: {
                    auto hi=pop().integer(),lo=pop().integer();auto obj=pop();
                    if(lo<0||hi<lo)throw std::runtime_error("Invalid slice");
                    if(auto a=std::get_if<Value::Array>(&obj.data)){
                        if(obj.kind==Value::Kind::Set||uint64_t(hi)>a->size())throw std::runtime_error("Invalid slice");
                        pub.emplace_back(Value::Array(a->begin()+lo,a->begin()+hi),obj.kind);
                    }
                    else if(auto s=std::get_if<std::string>(&obj.data)){
                        if(uint64_t(hi)>s->size())throw std::runtime_error("Invalid slice");
                        pub.emplace_back(s->substr(size_t(lo),size_t(hi-lo)));
                    }
                    else throw std::runtime_error("Not sliceable");
                    break;
                }

                case Opcode::Import: {
                    auto name=i.text;
                    if(name.size()>1&&name.front()=='"'&&name.back()=='"')
                        name=name.substr(1,name.size()-2);
                    load_module(name);
                    break;
                }

                case Opcode::Define:
                case Opcode::Closure: {
                    auto f=make_function(i,true);
                    if(i.op==Opcode::Define){f->name=i.text;frames.back().vars[i.text]=Value(f);}
                    else pub.emplace_back(f);
                    break;
                }
                case Opcode::Multi: {
                    if(i.names.empty())throw std::runtime_error("MULTI requires names");
                    auto values=take(i.names.size());
                    for(size_t j=0;j<i.names.size();++j)frames.back().vars[i.names[j]]=std::move(values[j]);
                    break;
                }
                case Opcode::Enum: {
                    Value::Dict d;for(size_t j=0;j<i.names.size();++j)
                        if(!d.emplace(i.names[j],Value(int64_t(j))).second)throw std::runtime_error("Duplicate enum member");
                    frames.back().vars[i.text]=Value(std::move(d));break;
                }
                case Opcode::CompoundName: {
                    if(i.names.size()!=1)throw std::runtime_error("Invalid COMPOUND_NAME operands");
                    auto rhs=pop();auto& x=frames.back().vars.at(i.text);x=binary(i.names[0],x,rhs);break;
                }
                case Opcode::CompoundAttrName: {
                    if(i.names.size()!=2)throw std::runtime_error("Invalid COMPOUND_ATTR_NAME operands");
                    auto rhs=pop();auto& d=std::get<Value::Dict>(frames.back().vars.at(i.text).data);
                    auto& x=d.at(i.names[0]);x=binary(i.names[1],x,rhs);break;
                }
                case Opcode::IfBlock:case Opcode::While:case Opcode::For:
                    if(!pop().truth())ip=i.target;
                    break;
                case Opcode::Each: {
                    if(i.target<=current)throw std::runtime_error("EACH requires a forward end label");
                    auto& its=frames.back().iterators;
                    if(!its.count(current)){
                        auto v=pop();Value::Array a;
                        if(auto x=std::get_if<Value::Array>(&v.data))a=std::move(*x);
                        else if(auto x=std::get_if<Value::Dict>(&v.data)){for(auto& kv:*x)a.emplace_back(kv.first);}
                        else if(auto x=std::get_if<std::string>(&v.data)){for(char c:*x)a.emplace_back(std::string(1,c));}
                        else throw std::runtime_error("EACH expects iterable");
                        its.emplace(current,Iter{std::move(a),0,i.target});
                    }
                    auto& it=its.at(current);
                    if(it.next==it.values.size()){its.erase(current);ip=i.target;}
                    else frames.back().vars[i.text]=it.values[it.next++];
                    break;
                }
                case Opcode::Switch: {
                    auto v=pop();ip=i.target;
                    for(auto& c:i.cases)if(v==c.first){ip=c.second;break;}
                    break;
                }
                case Opcode::Try: {
                    if(i.target<=current||i.count<=i.target)throw std::runtime_error("TRY requires forward catch/end labels");
                    frames.back().handlers.push_back({ip,i.target,i.count,pub});break;
                }
                case Opcode::WebBlock: {
                    auto tag=pop().text();
                    if(tag.empty()||i.target<=current||!std::isalpha(static_cast<unsigned char>(tag[0]))||
                        !std::all_of(tag.begin(),tag.end(),[](unsigned char c){return std::isalnum(c)||c=='-';}))
                        throw std::runtime_error("Invalid web tag or end");
                    std::cout<<"<"<<tag<<">";frames.back().web.push_back({ip,i.target,tag});break;
                }
                case Opcode::LoadMembers: {
                    auto& vars=frames.back().vars;
                    for(auto& name:i.names){
                        if(modules.count(i.text)){
                            if(!check_native(i.text,name))throw std::runtime_error("Unknown member: "+name);
                            vars[name]=native_ref(i.text+"."+name);
                        }else if(exports.count(i.text))vars[name]=exports.at(i.text).at(name);
                        else {
                            auto obj=vars.at(i.text);
                            vars[name]=std::get<Value::Dict>(obj.data).at(name);
                        }
                    }break;
                }
                case Opcode::Select:
                case Opcode::Call: {
                    auto args=take(i.count);
                    auto name=i.text;
                    std::shared_ptr<Callable> f;
                    if(name=="TOP"){
                        auto v=pop();if(auto p=std::get_if<std::shared_ptr<Callable>>(&v.data))f=*p;
                        else throw std::runtime_error("CALL TOP requires a function");
                    }else if(i.op==Opcode::Select&&i.count==0){
                        auto dot=name.find('.');
                        if(dot!=std::string::npos){
                            auto mod=name.substr(0,dot),member=name.substr(dot+1);
                            if(exports.count(mod)){auto v=exports.at(mod).at(member);if(v.data.index()!=7){pub.push_back(v);break;}}
                            else if(frames.back().vars.count(mod)){
                                auto& v=frames.back().vars.at(mod);if(auto d=std::get_if<Value::Dict>(&v.data)){pub.push_back(d->at(member));break;}
                            }
                        }
                        f=find_callable(name);
                    }else f=find_callable(name);
                    if(f){
                        if(f->native.empty()){enter(f,std::move(args));break;}
                        name=f->native;
                    }
                    auto dot=name.find('.');
                    std::string mod;
                    if(dot!=std::string::npos){
                        mod=name.substr(0,dot);name=name.substr(dot+1);
                        if(!modules.count(mod))throw std::runtime_error("Module not imported: "+mod);
                    }
                    if(!mod.empty()&&name=="init"&&args.empty())break; // IMPORT already initializes.
                    if(mod=="random"){
                        if(name=="randint"&&args.size()==2){
                            auto lo=args[0].integer(),hi=args[1].integer();
                            if(lo>hi)throw std::runtime_error("Invalid randint bounds");
                            pub.emplace_back(std::uniform_int_distribution<int64_t>(lo,hi)(random_engine()));
                        }else if(name=="random"&&args.empty()){
                            pub.emplace_back(std::generate_canonical<double,53>(random_engine()));
                        }else if(name=="seed"&&args.size()==1)random_engine().seed(uint64_t(args[0].integer()));
                        else if(name=="uniform"&&args.size()==2){
                            double x=args[0].number(),y=args[1].number();
                            pub.emplace_back(x+(y-x)*std::generate_canonical<double,53>(random_engine()));
                        }else if(name=="choice"&&args.size()==1){
                            auto& a=std::get<Value::Array>(args[0].data);
                            if(a.empty())throw std::runtime_error("Empty choice");
                            pub.push_back(a[std::uniform_int_distribution<size_t>(0,a.size()-1)(random_engine())]);
                        }else throw std::runtime_error("Unknown random function or arity: "+name);
                        break;
                    }
                    if(mod=="time"){
                        auto now=[](){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();};
                        if(name=="start"&&args.empty())pub.emplace_back(now());
                        else if(name=="time"&&args.empty())pub.emplace_back(std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count());
                        else if(name=="end"&&args.size()==1)pub.emplace_back(now()-args[0].number());
                        else if((name=="wait"||name=="sleep")&&args.size()==1){
                            double t=args[0].number();if(!std::isfinite(t)||t<0||t>86400)throw std::runtime_error("Invalid sleep duration");
                            std::this_thread::sleep_for(std::chrono::duration<double>(t));
                        }else if((name=="date"||name=="datetime")&&args.empty()){
                            auto t=std::time(nullptr);auto tm=std::localtime(&t);if(!tm)throw std::runtime_error("Invalid calendar time");
                            std::ostringstream s;s<<std::put_time(tm,name=="date"?"%Y-%m-%d":"%Y-%m-%dT%H:%M:%S");pub.emplace_back(s.str());
                        }else throw std::runtime_error("Unknown time function or arity: "+name);
                        break;
                    }
                    if(mod=="math"){
                        if(name=="pow"&&args.size()==2){pub.emplace_back(std::pow(args[0].number(),args[1].number()));break;}
                        if(args.size()!=1)throw std::runtime_error("Invalid math arity");
                        double x=args[0].number();
                        if(name=="sqrt"){
                            if(x<0)throw std::runtime_error("sqrt domain");
                            pub.emplace_back(std::sqrt(x));
                        }else if(name=="sin")pub.emplace_back(std::sin(x));
                        else if(name=="cos")pub.emplace_back(std::cos(x));
                        else if(name=="abs")pub.emplace_back(std::abs(x));
                        else if(name=="tan")pub.emplace_back(std::tan(x));
                        else if(name=="log")pub.emplace_back(std::log(x));
                        else if(name=="exp")pub.emplace_back(std::exp(x));
                        else if(name=="ceil"||name=="floor"){
                            double y=name=="ceil"?std::ceil(x):std::floor(x);
                            if(!std::isfinite(y)||y<-9223372036854775808.0||y>=9223372036854775808.0)throw std::runtime_error("Integer overflow");
                            pub.emplace_back(static_cast<int64_t>(y));
                        }
                        else throw std::runtime_error("Unknown math function: "+name);
                        break;
                    }
                    if((mod.empty()||mod=="Console")&&(name=="input"||name=="readln"||name=="input_int")&&args.size()<=1){
                        if(!args.empty())std::cout<<args[0].str()<<std::flush;
                        std::string line;
                        if(!std::getline(std::cin,line))throw std::runtime_error("End of input");
                        if(name=="input_int"){
                            size_t pos=0;auto n=std::stoll(line,&pos);
                            if(pos!=line.size())throw std::runtime_error("Invalid integer input");
                            pub.emplace_back(static_cast<int64_t>(n));
                        }else pub.emplace_back(std::move(line));
                        break;
                    }
                    if(mod.empty()&&name=="int"&&args.size()==1){
                        if(args[0].data.index()==1)pub.push_back(args[0]);
                        else {size_t pos=0;auto& t=args[0].text();auto n=std::stoll(t,&pos);
                            if(pos!=t.size())throw std::runtime_error("Invalid integer");
                            pub.emplace_back(static_cast<int64_t>(n));}
                        break;
                    }
                    if((mod.empty()||mod=="Console")&&(name=="print"||name=="println")){
                        for(const auto& x:args)std::cout<<x.str();
                        if(name=="println")std::cout<<'\n';
                    }
                    else if(name=="char"&&args.size()==1){
                        auto n=args[0].integer();if(n<0||n>255)throw std::runtime_error("Invalid byte");
                        pub.emplace_back(std::string(1,static_cast<char>(n)));
                    }
                    else if(name=="len"&&args.size()==1){
                        auto& d=args[0].data;
                        size_t n;
                        if(auto a=std::get_if<Value::Array>(&d))n=a->size();
                        else if(auto s=std::get_if<std::string>(&d))n=s->size();
                        else if(auto m=std::get_if<Value::Dict>(&d))n=m->size();
                        else throw std::runtime_error("No length");
                        pub.emplace_back(static_cast<int64_t>(n));
                    }
                    else throw std::runtime_error("Unknown builtin or arity: "+i.text);
                    break;
                }

                case Opcode::CallNamed:
                case Opcode::CallNamedDirect: {
                    auto args=take(i.count);enter(make_function(i,false),std::move(args));break;
                }
                case Opcode::LoadLocal:
                    pub.push_back(frames.back().args.at(i.count));break;
                case Opcode::Signal: {
                    if(frames.size()==1)throw std::runtime_error("Return outside function");
                    Value result;
                    if(i.text=="return")result=pop();
                    else if(i.text!="return_void")throw std::runtime_error("Unknown signal: "+i.text);
                    ip=frames.back().return_ip;
                    close_web(frames.back());pub.resize(frames.back().base);
                    frames.pop_back();pub.push_back(std::move(result));break;
                }

                case Opcode::Special:
                    if(i.text=="exit"){
                        for(auto it=frames.rbegin();it!=frames.rend();++it)close_web(*it);
                        if(result)*result=frames.front().vars;
                        return 0;
                    }
                    else if(i.text=="assert"){if(!pop().truth())throw std::runtime_error("Assertion failed");}
                    else if(i.text=="raise")throw std::runtime_error(pop().str());
                    else throw std::runtime_error("Unknown special instruction: "+i.text);
                    break;

                case Opcode::Nop:
                    break;

                default:
                    throw std::runtime_error("Reserved opcode: "+std::string(info(i.op).name));
            }
            if(pub.size()>LIMIT)throw std::runtime_error("Operand stack overflow");
            }catch(const std::exception& e){
                while(frames.size()>1&&frames.back().handlers.empty()){
                    close_web(frames.back());pub.resize(frames.back().base);frames.pop_back();
                }
                if(frames.back().handlers.empty())throw;
                auto h=std::move(frames.back().handlers.back());frames.back().handlers.pop_back();
                pub=std::move(h.stack);pub.emplace_back(std::string(e.what()));ip=h.catch_ip;
            }
        }
        if(frames.size()!=1)throw std::runtime_error("Function ended without return");
        close_web(frames.back());if(result)*result=frames.front().vars;
        return 0;
    }
};
