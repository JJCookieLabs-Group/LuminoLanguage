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
            case Form::Constant:expect(2);i.value=literal(t[1]);break;
            case Form::Text:
                if(op==Opcode::Store&&t.size()==3&&t[1]=="TOP")i.text=t[2];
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

int main(int argc,char* argv[]){
    try{
        if(argc<2){cerr<<"Usage: VM file.lma | VM file.lmc | VM file.lmcx | VM --compile file.lma [output.lmc] | VM --compile-x file.lma [output.lmcx] | VM --run-lmc file.lma | VM --disassemble file.lmc | VM --verify file.lmc\n";return 1;}
        string command=argv[1];
        bool compile=command=="--compile"||command=="--compile-x",disassemble=command=="--disassemble";
        bool run_lmc=command=="--run-lmc",verify=command=="--verify";
        if((compile&&(argc<3||argc>4))||((disassemble||verify)&&argc!=3)||(run_lmc&&argc!=3)||(!compile&&!disassemble&&!verify&&!run_lmc&&argc!=2))
            throw runtime_error("Invalid arguments");
        filesystem::path path=argv[(compile||disassemble||run_lmc||verify)?2:1];
        ifstream file(path,ios::binary);
        if(!file)throw runtime_error("Cannot open file: "+path.string());
        Bytes bytes((istreambuf_iterator<char>(file)),istreambuf_iterator<char>());
        if(file.bad())throw runtime_error("Read error");
        bool binaryFile=bytes.size()>=4&&string(bytes.begin(),bytes.begin()+4)=="LMCX";
        if(official::is_lmc(bytes)){
            if(compile||run_lmc)throw runtime_error("Expected .lma source");
            auto p=official::Decoder(bytes).decode();official::validate(p);
            if(verify){cout<<"LMC2 subset verified\n";return 0;}if(disassemble){official::disassemble(p);return 0;}return official::execute(p);
        }
        if(verify)throw runtime_error("Expected LMC2 binary");
        if(run_lmc){istringstream input(string(bytes.begin(),bytes.end()));return official::execute(official::lower(parser(input)));}
        if(compile){
            if(binaryFile||path.extension()!=".lma")throw runtime_error("Expected .lma source");
            istringstream source(string(bytes.begin(),bytes.end()));
            auto dest=argc==4?filesystem::path(argv[3]):filesystem::path(path).replace_extension(command=="--compile-x"?".lmcx":".lmc");
            auto p=parser(source);bool legacy=command=="--compile-x"||dest.extension()==".lmcx";
            auto output=legacy?encode(p):official::Encoder().encode(official::lower(p));
            if(!legacy)official::validate(official::Decoder(output).decode());
            if(filesystem::exists(dest))throw runtime_error("Output already exists");
            ofstream out(dest,ios::binary);
            if(!out)throw runtime_error("Cannot write file");
            out.write(reinterpret_cast<const char*>(output.data()),output.size());
            if(!out)throw runtime_error("Write error");
            cout<<output.size()<<" bytes written\n";
            return 0;
        }
        if(disassemble){
            auto p=decode(bytes);
            for(size_t j=0;j<p.size();j++){
                const auto& i=p[j];cout<<j<<": "<<info(i.op).name;
                switch(info(i.op).form){
                    case Form::Constant:
                        if(i.value.data.index()==4)cout<<" "<<quoted(i.value.text());
                        else cout<<" "<<i.value.str();
                        break;
                    case Form::Text:cout<<" "<<i.text;break;
                    case Form::Count:cout<<" "<<i.count;break;
                    case Form::Target:cout<<" "<<i.target;break;
                    case Form::TextCount:cout<<" "<<i.text<<" "<<i.count;break;
                    case Form::TargetCount:cout<<" "<<i.target<<" "<<i.count;break;
                    case Form::Names:case Form::TextNames:
                        if(info(i.op).form==Form::TextNames)cout<<" "<<i.text;
                        for(auto& x:i.names)cout<<" "<<x;
                        break;
                    case Form::TextTarget:cout<<" "<<i.text<<" "<<i.target;break;
                    case Form::TextTargetCount:cout<<" "<<i.text<<" "<<i.target<<" "<<i.count;break;
                    case Form::TargetPair:cout<<" "<<i.target<<" "<<i.count;break;
                    case Form::SwitchTable:
                        cout<<" "<<i.target;for(auto& x:i.cases){cout<<" ";if(x.first.data.index()==4)cout<<quoted(x.first.text());else cout<<x.first.str();cout<<" "<<x.second;}break;
                    default:break;
                }
                cout<<'\n';
            }
            return 0;
        }
        if(!binaryFile){
            if(path.extension()!=".lma")throw runtime_error("Expected LMCX binary or .lma source");
            istringstream source(string(bytes.begin(),bytes.end()));
            auto p=parser(source);
            bytes=encode(p);
        }
        vm machine;machine.directory=filesystem::absolute(path).parent_path();
        machine.source_loader=[](const filesystem::path& p){ifstream in(p);if(!in)throw runtime_error("Cannot open module: "+p.string());return parser(in);};
        return machine.exec(bytes);
    }catch(const exception& e){cerr<<"LMCX Error: "<<e.what()<<'\n';return 1;}
}
