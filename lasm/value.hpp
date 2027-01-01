#pragma once
#include <variant>
#include <string>
#include <vector>
#include <map>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <memory>
struct Callable;
struct Instruction;

struct Value {
    using Array = std::vector<Value>;
    using Dict = std::map<std::string, Value>;
    std::variant<std::monostate, int64_t, double, bool, std::string, Array, Dict, std::shared_ptr<Callable>> data;
    enum class Kind { List, Tuple, Set } kind = Kind::List;

    Value() = default;
    explicit Value(int64_t v):data(v){}
    explicit Value(double v):data(v){}
    explicit Value(bool v):data(v){}
    explicit Value(std::string v):data(std::move(v)){}
    explicit Value(Array v, Kind k=Kind::List):data(std::move(v)),kind(k){}
    explicit Value(Dict v):data(std::move(v)){}
    explicit Value(std::shared_ptr<Callable> v):data(std::move(v)){}
    bool operator==(const Value& b) const { return kind==b.kind && data==b.data; }
    int64_t integer() const {
        if(auto p=std::get_if<int64_t>(&data)) return *p;
        throw std::runtime_error("Expected integer");
    }
    double number() const {
        if(auto p=std::get_if<double>(&data)) return *p;
        return static_cast<double>(integer());
    }
    const std::string& text() const {
        if(auto p=std::get_if<std::string>(&data)) return *p;
        throw std::runtime_error("Expected string");
    }
    bool truth() const {
        switch(data.index()) {
            case 0:return false;
            case 1:return integer()!=0;
            case 2:return number()!=0;
            case 3:return std::get<bool>(data);
            case 4:return !text().empty();
            case 5:return !std::get<Array>(data).empty();
            case 6:return !std::get<Dict>(data).empty();
            case 7:return true;
        }
        return false;
    }
    std::string str() const {
        switch(data.index()) {
            case 0:return "VOID";
            case 1:return std::to_string(integer());
            case 2:{std::ostringstream s;s<<number();return s.str();}
            case 3:return std::get<bool>(data)?"TRUE":"FALSE";
            case 4:return text();
            case 5:{
                std::string s=kind==Kind::Tuple?"(":kind==Kind::Set?"{":"[";
                bool first=true;
                for(const auto& x:std::get<Array>(data)){if(!first)s+=", ";first=false;s+=x.str();}
                return s+(kind==Kind::Tuple?")":kind==Kind::Set?"}":"]");
            }
            case 6:{
                std::string s="{";bool first=true;
                for(const auto& [key,v]:std::get<Dict>(data)){if(!first)s+=", ";first=false;s+=key+": "+v.str();}
                return s+"}";
            }
        }
        if(data.index()==7)return "<function>";
        return {};
    }
};
struct Callable {
    uint32_t target=0,arity=0;
    std::string name,native,directory;
    std::shared_ptr<const std::vector<Instruction>> program;
    std::map<std::string,Value> captures;
};

inline int64_t checkedInt(const std::string& op,int64_t a,int64_t b) {
    constexpr auto lo=std::numeric_limits<int64_t>::min();
    constexpr auto hi=std::numeric_limits<int64_t>::max();
    auto overflow=[](){throw std::runtime_error("Integer overflow");};
    if(op=="+"){
        if((b>0&&a>hi-b)||(b<0&&a<lo-b))overflow();
        return a+b;
    }
    if(op=="-"){
        if((b>0&&a<lo+b)||(b<0&&a>hi+b))overflow();
        return a-b;
    }
    if(op=="*"){
        if(a>0 ? (b>0 ? a>hi/b : b<lo/a) :
           a<0 ? (b>0 ? a<lo/b : b<0 && a<hi/b) : false)overflow();
        return a*b;
    }
    if(op=="/%"||op=="%"){
        if(b==0)throw std::runtime_error("Division by zero");
        if(a==lo&&b==-1){if(op=="%")return 0;overflow();}
        auto q=a/b,r=a%b;
        if(r!=0&&((r<0)!=(b<0))){--q;r+=b;}
        return op=="%"?r:q;
    }
    throw std::runtime_error("Unknown integer operator: "+op);
}

inline Value binary(const std::string& op,const Value& a,const Value& b) {
    if(op=="AND")return Value(a.truth()&&b.truth());
    if(op=="OR")return Value(a.truth()||b.truth());
    if(op=="==")return Value(a==b);
    if(op=="!=")return Value(!(a==b));
    if(op=="+"&&a.data.index()==4&&b.data.index()==4)return Value(a.text()+b.text());
    bool ints=a.data.index()==1&&b.data.index()==1;
    if(op=="<"||op=="<="||op==">"||op==">="){
        if(ints){auto x=a.integer(),y=b.integer();return Value(op=="<"?x<y:op=="<="?x<=y:op==">"?x>y:x>=y);}
        auto x=a.number(),y=b.number();return Value(op=="<"?x<y:op=="<="?x<=y:op==">"?x>y:x>=y);
    }
    if(ints&&op!="/")return Value(checkedInt(op,a.integer(),b.integer()));
    double x=a.number(),y=b.number();
    if(op=="+")return Value(x+y);
    if(op=="-")return Value(x-y);
    if(op=="*")return Value(x*y);
    if(op=="/"){if(y==0)throw std::runtime_error("Division by zero");return Value(x/y);}
    throw std::runtime_error("Unknown binary operator: "+op);
}
inline Value unary(const std::string& op,const Value& a) {
    if(op=="NOT")return Value(!a.truth());
    if(op=="-")return a.data.index()==1?Value(checkedInt("-",0,a.integer())):Value(-a.number());
    if(op=="+"){a.number();return a;}
    throw std::runtime_error("Unknown unary operator: "+op);
}
