#pragma once
#include "bytecode.hpp"
#include <iostream>
#include <unordered_map>

struct vm {
    struct Frame {
        size_t return_ip=0,base=0;
        std::unordered_map<std::string,Value> vars;
        std::vector<Value> args;
    };

    // Load bytecode once, then run a simple opcode switch.
    int exec(const Bytes& bytes) {
        try {
            return run(decode(bytes));
        } catch(const std::exception& e) {
            std::cerr<<"LMCX Error: "<<e.what()<<'\n';
            return 1;
        }
    }

    int run(const Program& code) {
        std::vector<Value> pub;
        std::vector<Frame> frames(1);
        size_t ip=0;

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

        while(ip<code.size()) {
            const auto& i=code[ip++];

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

                case Opcode::Call: {
                    auto args=take(i.count);
                    if(i.text=="print"||i.text=="println"){
                        for(const auto& x:args)std::cout<<x.str();
                        if(i.text=="println")std::cout<<'\n';
                    }
                    else if(i.text=="char"&&args.size()==1){
                        auto n=args[0].integer();if(n<0||n>255)throw std::runtime_error("Invalid byte");
                        pub.emplace_back(std::string(1,static_cast<char>(n)));
                    }
                    else if(i.text=="len"&&args.size()==1){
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
                    if(frames.size()>=1024)throw std::runtime_error("Call stack overflow");
                    auto args=take(i.count);
                    frames.push_back({ip,pub.size(),{},std::move(args)});
                    ip=i.target;break;
                }
                case Opcode::LoadLocal:
                    pub.push_back(frames.back().args.at(i.count));break;
                case Opcode::Signal: {
                    if(frames.size()==1)throw std::runtime_error("Return outside function");
                    Value result;
                    if(i.text=="return")result=pop();
                    else if(i.text!="return_void")throw std::runtime_error("Unknown signal: "+i.text);
                    ip=frames.back().return_ip;
                    pub.resize(frames.back().base);
                    frames.pop_back();pub.push_back(std::move(result));break;
                }

                case Opcode::Special:
                    if(i.text=="exit")return 0;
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
        }

        if(frames.size()!=1)throw std::runtime_error("Function ended without return");
        return 0;
    }
};
