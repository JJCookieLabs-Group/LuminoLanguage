#include "vm.hpp"
#include "lmc2.hpp"
#include <fstream>
#include <sstream>
#include <iostream>
#include <unordered_map>
#include <iomanip>
#include <cctype>
#include <filesystem>
using namespace std;

// A small line-based assembler. Quotes preserve spaces; ; starts a comment.
vector<string> lexer(const string& line) {
    vector<string> tokens;
    size_t i=0;
    while(i<line.size()){
        if(isspace(static_cast<unsigned char>(line[i]))){++i;continue;}
        if(line[i]==';')break;
        size_t start=i;
        if(line[i]=='"'){
            ++i;bool closed=false;
            while(i<line.size()){
                char c=line[i++];
                if(c=='\\'){if(i<line.size())++i;else break;}
                else if(c=='"'){closed=true;break;}
            }
            if(!closed)throw runtime_error("Unclosed string");
            if(i<line.size()&&!isspace(static_cast<unsigned char>(line[i]))&&line[i]!=';')
                throw runtime_error("Missing space after string");
        }else while(i<line.size()&&!isspace(static_cast<unsigned char>(line[i]))&&line[i]!=';')++i;
        tokens.push_back(line.substr(start,i-start));
    }
    return tokens;
}

Value literal(const string& s){
    if(s=="VOID")return Value();
    if(s=="TRUE")return Value(true);
    if(s=="FALSE")return Value(false);
    if(s.size()>=2&&s.front()=='"'&&s.back()=='"'){
        string result;
        for(size_t i=1;i<s.size()-1;i++){
            char c=s[i];
            if(c=='\\'){
                if(++i>=s.size()-1)throw runtime_error("Invalid escape");
                switch(s[i]){
                    case 'n':c='\n';break;case 'r':c='\r';break;case 't':c='\t';break;
                    case '\\':c='\\';break;case '"':c='"';break;
                    default:throw runtime_error("Invalid escape");
                }
            }
            result+=c;
        }
        return Value(result);
    }
    size_t consumed=0;
    if(s.find_first_of(".eE")!=string::npos){
        double x=stod(s,&consumed);
        if(consumed!=s.size()||!isfinite(x))throw runtime_error("Invalid float");
        return Value(x);
    }
    auto x=stoll(s,&consumed);
    if(consumed!=s.size())throw runtime_error("Invalid integer");
    return Value(static_cast<int64_t>(x));
}

uint32_t count(const string& s){
    auto v=literal(s).integer();
    if(v<0||v>LIMIT)throw runtime_error("Invalid count");
    return static_cast<uint32_t>(v);
}

Program parser(istream& source) {
    unordered_map<string,uint32_t> labels;
    vector<vector<string>> lines;
    string line;
    // First pass: label addresses in instruction units.
    while(getline(source,line)){
        auto tokens=lexer(line);
        if(tokens.empty())continue;
        if(tokens[0].back()==':'){
            auto name=tokens[0].substr(0,tokens[0].size()-1);
            if(name.empty()||!labels.emplace(name,static_cast<uint32_t>(lines.size())).second)
                throw runtime_error("Invalid or duplicate label: "+name);
            tokens.erase(tokens.begin());
        }
        if(!tokens.empty()){
            if(lines.size()>=LIMIT)throw runtime_error("Too many instructions");
            lines.push_back(std::move(tokens));
        }
    }
    Program code;
    auto target=[&](const string& s){
        auto it=labels.find(s);
        auto n=it==labels.end()?count(s):it->second;
        if(n>=lines.size())throw runtime_error("Invalid address: "+s);
        return n;
    };
    // Second pass: encode the instruction and its operands.
    for(const auto& t:lines){
        auto op=t[0]=="HALT"?Opcode::Special:parseOpcode(t[0]);
        Instruction i{};i.op=op;
        auto expect=[&](size_t n){if(t.size()!=n)throw runtime_error("Wrong number of operands: "+t[0]);};
        if(t[0]=="HALT"){expect(1);i.text="exit";}
        else switch(info(op).form){
            case Form::None:expect(1);break;
            case Form::Constant:{
                expect(2);
                // Keep the original signed-int literal behavior. Carry unsigned 64-bit
                // values above INT64_MAX losslessly in native LMC2, not legacy LMCX.
                auto digits=t[1];if(!digits.empty()&&digits.front()=='+')digits.erase(0,1);
                if(!digits.empty()&&all_of(digits.begin(),digits.end(),[](char c){return c>='0'&&c<='9';})){
                    auto n=stoull(digits);
                    if(n>uint64_t(INT64_MAX)){i.wide_literal=n;break;}
                }
                i.value=literal(t[1]);break;}
            case Form::Text:
                if(op==Opcode::Store&&t.size()==3&&t[1]=="TOP")i.text=t[2];
                else if(op==Opcode::ImportDefault&&t.size()==3&&t[2]=="."){i.text=t[1];i.names={"."};}
                else if(op==Opcode::Declare&&t.size()==3){
                    if(!fixed_annotation(t[2]))throw runtime_error("Unsupported fixed annotation: "+t[2]);
                    i.text=t[1];i.names={t[2]};
                }
                else {expect(2);i.text=t[1];}
                break;
            case Form::Count:expect(2);i.count=count(t[1]);break;
            case Form::Target:expect(2);i.target=target(t[1]);break;
            case Form::TextCount:expect(3);i.text=t[1];i.count=count(t[2]);break;
            case Form::TargetCount:expect(3);i.target=target(t[1]);i.count=count(t[2]);break;
            case Form::Names:case Form::TextNames:{
                size_t first=1;
                if(info(op).form==Form::TextNames){if(t.size()<3)throw runtime_error("Missing name operands");i.text=t[1];first=2;}
                if(t.size()<=first)throw runtime_error("Missing name operands");
                i.names.assign(t.begin()+first,t.end());
                if(op==Opcode::CompoundName&&i.names.size()!=1)throw runtime_error("COMPOUND_NAME name operator");
                if(op==Opcode::CompoundAttrName&&i.names.size()!=2)throw runtime_error("COMPOUND_ATTR_NAME object member operator");
                break;}
            case Form::TextTarget:expect(3);i.text=t[1];i.target=target(t[2]);break;
            case Form::TextTargetCount:expect(4);i.text=t[1];i.target=target(t[2]);i.count=count(t[3]);break;
            case Form::TargetPair:expect(3);i.target=target(t[1]);i.count=target(t[2]);break;
            case Form::SwitchTable:
                if(t.size()<2||(t.size()-2)%2)throw runtime_error("SWITCH default value label ...");
                i.target=target(t[1]);for(size_t k=2;k<t.size();k+=2)i.cases.emplace_back(literal(t[k]),target(t[k+1]));break;
            case Form::Reserved:throw runtime_error("Reserved opcode: "+t[0]);
        }
        code.push_back(std::move(i));
    }
    return code;
}

