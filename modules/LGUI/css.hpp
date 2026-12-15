#pragma once
#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <stdexcept>
#include <sstream>
#include <cstdint>

namespace lgui_css {
using std::string;
inline string trim(string s){
    auto ws=[](unsigned char c){return std::isspace(c)!=0;};
    s.erase(s.begin(),std::find_if_not(s.begin(),s.end(),ws));
    s.erase(std::find_if_not(s.rbegin(),s.rend(),ws).base(),s.end());
    return s;
}
inline string lower(string s){for(char& c:s)c=char(std::tolower((unsigned char)c));return s;}
inline bool ident(char c){return std::isalnum((unsigned char)c)||c=='_'||c=='-';}
inline string unquote(string s){s=trim(s);if(s.size()>=2&&((s.front()=='"'&&s.back()=='"')||(s.front()=='\''&&s.back()=='\'')))return s.substr(1,s.size()-2);return s;}
inline std::vector<string> split(const string& s,char sep){
    std::vector<string> out;size_t start=0;char quote=0;int depth=0;
    for(size_t i=0;i<s.size();++i){char c=s[i];if(quote){if(c=='\\'&&i+1<s.size())++i;else if(c==quote)quote=0;}else if(c=='"'||c=='\'')quote=c;else if(c=='(')++depth;else if(c==')')--depth;else if(c==sep&&depth==0){out.push_back(trim(s.substr(start,i-start)));start=i+1;}}
    if(quote||depth)throw std::runtime_error("CSS: unclosed string or parentheses");
    out.push_back(trim(s.substr(start)));return out;
}
inline string comments(const string& s){
    string out;char q=0;
    for(size_t i=0;i<s.size();++i){char c=s[i];if(q){out+=c;if(c=='\\'&&i+1<s.size())out+=s[++i];else if(c==q)q=0;}else if(c=='"'||c=='\''){q=c;out+=c;}else if(c=='/'&&i+1<s.size()&&s[i+1]=='*'){auto end=s.find("*/",i+2);if(end==string::npos)throw std::runtime_error("CSS: unclosed comment");out+=' ';i=end+1;}else out+=c;}
    if(q)throw std::runtime_error("CSS: unclosed string");return out;
}
struct Node{string kind,id;std::set<string> classes,states;};
struct Selector{
    string kind,id;std::set<string> classes,states;int specificity=0;
    bool matches(const Node& n)const{
        if(!kind.empty()&&kind!=n.kind)return false;
        if(!id.empty()&&id!=n.id)return false;
        for(auto& c:classes)if(!n.classes.count(c))return false;
        for(auto& c:states)if(!n.states.count(c))return false;
        return true;
    }
};
inline Selector selector(string s){
    s=trim(s);if(s.empty())throw std::runtime_error("CSS: empty selector");Selector r;size_t i=0;
    if(s[i]=='*')++i;
    else if(ident(s[i])){size_t b=i;while(i<s.size()&&ident(s[i]))++i;r.kind=lower(s.substr(b,i-b));r.specificity++;}
    while(i<s.size()){
        char p=s[i++];if(p!='#'&&p!='.'&&p!=':')throw std::runtime_error("CSS: only simple compound selectors supported: "+s);
        size_t b=i;while(i<s.size()&&ident(s[i]))++i;if(b==i)throw std::runtime_error("CSS: invalid selector");
        string v=s.substr(b,i-b);
        if(p=='#'){if(!r.id.empty())throw std::runtime_error("CSS: multiple IDs");r.id=v;r.specificity+=100;}
        else if(p=='.'){r.classes.insert(v);r.specificity+=10;}
        else{if(v!="hover"&&v!="active"&&v!="focus"&&v!="disabled"&&v!="checked")throw std::runtime_error("CSS: unsupported pseudo-class "+v);r.states.insert(v);r.specificity+=10;}
    }return r;
}
using Props=std::map<string,string>;
struct Rule{Selector selector;Props props;};
inline std::vector<Rule> parse(const string& input){
    if(input.size()>1048576)throw std::runtime_error("CSS: file too large");
    string s=comments(input);std::vector<Rule> rules;size_t pos=0;
    while(pos<s.size()){
        auto b=s.find('{',pos);
        if(b==string::npos){if(!trim(s.substr(pos)).empty())throw std::runtime_error("CSS: expected {");break;}
        auto e=s.find('}',b+1);if(e==string::npos)throw std::runtime_error("CSS: expected }");
        Props props;
        for(auto& d:split(s.substr(b+1,e-b-1),';')){
            if(d.empty())continue;auto c=d.find(':');if(c==string::npos)throw std::runtime_error("CSS: expected property:value");
            string key=lower(trim(d.substr(0,c))),value=trim(d.substr(c+1));if(key.empty()||value.empty())throw std::runtime_error("CSS: empty declaration");
            props[key]=value;
        }
        for(auto& v:split(s.substr(pos,b-pos),',')){rules.push_back({selector(v),props});if(rules.size()>4096)throw std::runtime_error("CSS: too many rules");}
        pos=e+1;
    }return rules;
}
inline Props cascade(const std::vector<Rule>& rules,const Node& n,const Props& inherited={}){
    Props result=inherited;std::map<string,int> scores;
    for(auto& r:rules)if(r.selector.matches(n))for(auto& p:r.props){
        auto it=scores.find(p.first);if(it==scores.end()||r.selector.specificity>=it->second){scores[p.first]=r.selector.specificity;result[p.first]=p.second;}
    }return result;
}
inline string get(const Props& p,const string& k,const string& def=""){auto i=p.find(k);return i==p.end()?def:i->second;}
inline int length(string s,int basis,int fallback){
    s=trim(s);if(s.empty()||s=="auto")return fallback;
    double factor=1;if(s.back()=='%'){factor=basis/100.0;s.pop_back();}else if(s.size()>2&&s.substr(s.size()-2)=="px")s.resize(s.size()-2);
    try{size_t end=0;double v=std::stod(s,&end)*factor;if(end!=s.size()||!std::isfinite(v))return fallback;return int(std::lround(std::clamp(v,-32768.0,32768.0)));}catch(...){return fallback;}
}
inline uint32_t color(string s,uint32_t fallback){
    s=lower(trim(s));static const std::map<string,uint32_t> names={{"white",0xffffff},{"black",0},{"red",0xff0000},{"green",0x008000},{"blue",0x0000ff},{"gray",0x808080},{"grey",0x808080},{"yellow",0xffff00},{"navy",0x000080},{"orange",0xffa500}};
    auto it=names.find(s);if(it!=names.end())return it->second;
    if(s.size()==4&&s[0]=='#')s=string("#")+s[1]+s[1]+s[2]+s[2]+s[3]+s[3];
    if(s.size()!=7||s[0]!='#'||!std::all_of(s.begin()+1,s.end(),[](unsigned char c){return std::isxdigit(c)!=0;}))return fallback;
    return uint32_t(std::stoul(s.substr(1),nullptr,16));
}
}
