#pragma once
#include <iostream>
#include <sstream>
#include <set>
#include <vector>
namespace lumino_debug {
struct Terminate{};
inline string quoted_json(const string& s){
    static const char* hex="0123456789abcdef";
    string out="\"";
    for(size_t i=0;i<s.size();){
        unsigned char c=s[i++];
        if(c=='"'||c=='\\'){out+='\\';out+=char(c);}
        else if(c<32){out+="\\u00";out+=hex[c>>4];out+=hex[c&15];}
        else if(c<128)out+=char(c);
        else{
            unsigned n=c>=0xc2&&c<=0xdf?1:c>=0xe0&&c<=0xef?2:c>=0xf0&&c<=0xf4?3:0;
            bool ok=n&&i+n<=s.size();
            if(ok){unsigned char d=s[i];if((c==0xe0&&d<0xa0)||(c==0xed&&d>=0xa0)||(c==0xf0&&d<0x90)||(c==0xf4&&d>=0x90))ok=false;
                for(unsigned j=0;j<n;++j)if((static_cast<unsigned char>(s[i+j])&0xc0)!=0x80)ok=false;}
            if(ok){out+=char(c);out.append(s,i,n);i+=n;}
            else out+="\\ufffd";
        }
    }
    out+='"';return out;
}
inline void emit(const string& json){cerr<<"LUMINO_DEBUG "<<json<<'\n'<<flush;}
inline string preview(const V& v){
    if(!v)return "<unavailable>";
    switch(v->type_id){
    case LVSId::Void:return "VOID";
    case LVSId::Unset:return "<uninitialized>";
    case LVSId::Bool:return v->b()?"TRUE":"FALSE";
    case LVSId::SmallInt:return to_string(v->small_value());
    case LVSId::BigInt:return "<large integer>";
    case LVSId::Float:case LVSId::Complex:return show(v);
    case LVSId::String:{const auto& text=v->sread();return text.size()>240?text.substr(0,240)+"...":text;}
    // Do not invoke user functions, stringify recursive objects or
    // materialize compact storage just to show a debugger preview.
    case LVSId::List:case LVSId::Tuple:case LVSId::Set:case LVSId::Bytes:case LVSId::Dict:return "<"+v->k()+" collection>";
    case LVSId::Function:return "<function>";
    case LVSId::Native:return "<native>";
    default:return "<"+v->k()+">";
    }
}
enum class Mode{Continue,Entry,In,Next,Out};
struct Frame{string name;int line=0;};
struct Session{
    S main_root;
    set<int> executable,breakpoints;
    vector<Frame> frames{{"<main>",0}};
    Mode mode=Mode::Continue;
    size_t stepping_depth=1;
    bool initial=true;
    explicit Session(S root):main_root(std::move(root)){}
    bool main_source(const S& s)const{return s&&s->root.lock()==main_root;}
    void collect(const lvm::P& p,set<const lvm::Code*>& visited){
        if(!p||!visited.insert(p.get()).second)return;
        for(const auto& i:p->ins){
            if(i.line>0)executable.insert(i.line);
            for(const auto& b:i.blocks)collect(b,visited);
            if(i.fn){collect(i.fn->body,visited);for(const auto& param:i.fn->params)collect(param.fallback,visited);}
        }
    }
    void commands(){
        string command;
        while(getline(cin,command)){
            if(!command.empty()&&command.back()=='\r')command.pop_back();
            istringstream input(command);string verb;input>>verb;
            if(verb=="breakpoints"){
                breakpoints.clear();int line;
                while(input>>line)if(executable.count(line))breakpoints.insert(line);
                string json="{\"event\":\"breakpoints\",\"lines\":[";bool first=true;
                for(int l:breakpoints){if(!first)json+=',';first=false;json+=to_string(l);}emit(json+"]}");continue;
            }
            if(verb=="terminate")throw Terminate{};
            stepping_depth=frames.size();
            if(verb=="continue")mode=Mode::Continue;
            else if(verb=="stepIn")mode=initial?Mode::Entry:Mode::In;
            else if(verb=="next")mode=initial?Mode::Entry:Mode::Next;
            else if(verb=="stepOut")mode=Mode::Out;
            else{emit("{\"event\":\"error\",\"message\":\"unknown debugger command\"}");continue;}
            initial=false;return;
        }
        throw Terminate{};
    }
    void statement(int line,const S& s){
        if(line<=0||!main_source(s))return;
        frames.back().line=line;
        string reason;
        if(mode==Mode::Entry)reason="entry";
        else if(breakpoints.count(line))reason="breakpoint";
        else if(mode==Mode::In||(mode==Mode::Next&&frames.size()<=stepping_depth)||(mode==Mode::Out&&frames.size()<stepping_depth))reason="step";
        if(reason.empty())return;
        string json="{\"event\":\"stopped\",\"reason\":"+quoted_json(reason)+",\"line\":"+to_string(line)+",\"depth\":"+to_string(frames.size()-1)+",\"frames\":[";
        bool first=true;
        for(auto it=frames.rbegin();it!=frames.rend();++it){if(!first)json+=',';first=false;json+="{\"name\":"+quoted_json(it->name)+",\"line\":"+to_string(it->line)+"}";}
        json+="],\"variables\":[";first=true;
        set<string> names;size_t count=0;
        for(auto env=s;env&&count<100;env=env->parent())for(const auto& [name,b]:env->data){
            if(count>=100)break;
            if(name.empty()||static_cast<unsigned char>(name[0])<32||!names.insert(name).second||!b.v||b.v->type_id==LVSId::Native||b.v->type_id==LVSId::Module||b.v->type_id==LVSId::Function)continue;
            if(!first)json+=',';first=false;++count;
            json+="{\"name\":"+quoted_json(name)+",\"value\":"+quoted_json(preview(b.v))+",\"type\":"+quoted_json(b.v->k())+"}";
        }
        emit(json+"]}");commands();
    }
};
inline thread_local Session* current=nullptr;
inline bool active(){return current!=nullptr;}
inline void statement(int line,const S& s){if(current)current->statement(line,s);}
struct FrameGuard{
    bool pushed=false;
    FrameGuard(const string& name,const S& scope){if(current&&current->main_source(scope)){current->frames.push_back({name,0});pushed=true;}}
    ~FrameGuard(){if(pushed)current->frames.pop_back();}
};
struct SessionGuard{explicit SessionGuard(Session& s){current=&s;}~SessionGuard(){current=nullptr;}};
inline void reject_input(){if(active())throw Error("console input unavailable in debug mode; stdin carries debugger commands");}
}
