#pragma once
#include "opcodes.hpp"
#include "value.hpp"
#include <cstring>
#include <iomanip>
#include <optional>
#include <string_view>

using Bytes = std::vector<unsigned char>;
// Canonical LMC2 signed magnitude, matching the runtime's 32768-byte BigInt bound.
inline constexpr size_t BIG_LITERAL_MAX_BYTES=32768;
struct BigLiteral {
    bool negative=false;
    Bytes magnitude;
};
inline std::optional<BigLiteral> wide_decimal(std::string_view digits) {
    bool negative=!digits.empty()&&digits.front()=='-';
    if(!digits.empty()&&(digits.front()=='+'||digits.front()=='-'))digits.remove_prefix(1);
    if(digits.empty()||!std::all_of(digits.begin(),digits.end(),[](char c){return c>='0'&&c<='9';}))return {};
    auto first=digits.find_first_not_of('0');
    if(first==std::string_view::npos)return {};
    digits.remove_prefix(first);
    const std::string_view limit=negative?"9223372036854775808":"9223372036854775807";
    if(digits.size()<limit.size()||(digits.size()==limit.size()&&digits<=limit))return {};
    // 262144 bits can contain at most 78914 decimal digits.
    if(digits.size()>78914)throw std::runtime_error("LASM integer literal exceeds LMC2 BigInt limit");
    std::vector<uint32_t> words;
    for(size_t pos=0;pos<digits.size();){
        uint32_t chunk=0,multiplier=1;
        size_t end=std::min(pos+9,digits.size());
        for(;pos<end;++pos){chunk=chunk*10+uint32_t(digits[pos]-'0');multiplier*=10;}
        uint64_t carry=chunk;
        for(auto& word:words){auto n=uint64_t(word)*multiplier+carry;word=uint32_t(n);carry=n>>32;}
        if(carry)words.push_back(uint32_t(carry));
        if(words.size()>BIG_LITERAL_MAX_BYTES/4)throw std::runtime_error("LASM integer literal exceeds LMC2 BigInt limit");
    }
    BigLiteral result{negative,{}};
    result.magnitude.reserve(words.size()*4);
    for(auto word:words)for(unsigned b=0;b<4;++b)result.magnitude.push_back(uint8_t(word>>(8*b)));
    while(!result.magnitude.empty()&&result.magnitude.back()==0)result.magnitude.pop_back();
    return result;
}
inline std::string decimal_text(const BigLiteral& value) {
    std::vector<uint32_t> words((value.magnitude.size()+3)/4);
    for(size_t i=0;i<value.magnitude.size();++i)words[i/4]|=uint32_t(value.magnitude[i])<<(8*(i%4));
    std::vector<uint32_t> chunks;
    while(!words.empty()){
        uint64_t remainder=0;
        for(size_t i=words.size();i>0;--i){auto n=(remainder<<32)|words[i-1];words[i-1]=uint32_t(n/1000000000);remainder=n%1000000000;}
        chunks.push_back(uint32_t(remainder));
        while(!words.empty()&&words.back()==0)words.pop_back();
    }
    if(chunks.empty())return "0";
    std::ostringstream out;
    if(value.negative)out<<'-';
    out<<chunks.back();
    for(size_t i=chunks.size()-1;i>0;--i)out<<std::setfill('0')<<std::setw(9)<<chunks[i-1];
    return out.str();
}

// Format LMCX v1, not official LMC2. All sizes and addresses use little endian.
struct Instruction {
    Opcode op;
    Value value;
    std::optional<BigLiteral> wide_literal; // native LMC2 signed integers beyond int64
    std::string text;
    uint32_t count=0,target=0;
    std::vector<std::string> names;
    std::vector<std::pair<Value,uint32_t>> cases;
};
using Program = std::vector<Instruction>;
inline constexpr uint32_t LIMIT=1000000;

struct Writer {
    Bytes code;
    void byte(uint8_t v){ code.push_back(v); }
    void u32(uint32_t v){for(int i=0;i<4;i++)byte(uint8_t(v>>(8*i)));}
    void u64(uint64_t v){for(int i=0;i<8;i++)byte(uint8_t(v>>(8*i)));}
    void text(const std::string& s){
        if(s.size()>LIMIT)throw std::runtime_error("String too large");
        u32(static_cast<uint32_t>(s.size()));code.insert(code.end(),s.begin(),s.end());
    }
    void constant(const Value& v){
        byte(static_cast<uint8_t>(v.data.index()));
        switch(v.data.index()){
            case 0:break;
            case 1:u64(static_cast<uint64_t>(v.integer()));break;
            case 2:{uint64_t bits;double n=v.number();static_assert(sizeof n==sizeof bits);std::memcpy(&bits,&n,8);u64(bits);break;}
            case 3:byte(v.truth()?1:0);break;
            case 4:text(v.text());break;
            default:throw std::runtime_error("Unsupported constant type");
        }
    }
};
struct Reader {
    const Bytes& code;
    size_t ip=0;
    uint8_t byte(){if(ip>=code.size())throw std::runtime_error("Truncated bytecode");return code[ip++];}
    uint32_t u32(){uint32_t v=0;for(int i=0;i<4;i++)v|=uint32_t(byte())<<(i*8);return v;}
    uint64_t u64(){uint64_t v=0;for(int i=0;i<8;i++)v|=uint64_t(byte())<<(i*8);return v;}
    std::string text(){auto n=u32();if(n>LIMIT||n>code.size()-ip)throw std::runtime_error("Invalid string length");std::string s(code.begin()+ip,code.begin()+ip+n);ip+=n;return s;}
    Value constant(){
        switch(byte()){
            case 0:return Value();
            case 1:{auto u=u64();auto n=u<=uint64_t(INT64_MAX)?static_cast<int64_t>(u):-1-static_cast<int64_t>(~u);return Value(n);}
            case 2:{auto u=u64();double d;std::memcpy(&d,&u,8);return Value(d);}
            case 3:{auto b=byte();if(b>1)throw std::runtime_error("Invalid bool");return Value(b!=0);}
            case 4:return Value(text());
            default:throw std::runtime_error("Invalid constant tag");
        }
    }
};
inline Bytes encode(const Program& program){
    if(program.size()>LIMIT)throw std::runtime_error("Too many instructions");
    Writer w;for(unsigned char c:std::string("LMCX"))w.byte(c);w.byte(1);w.u32(static_cast<uint32_t>(program.size()));
    for(const auto& i:program){
        if(i.wide_literal)throw std::runtime_error("LASM BigInt requires canonical LMC2; legacy LMCX supports signed 64-bit literals only");
        if(i.op==Opcode::ImportDefault||(i.op==Opcode::Declare&&!i.names.empty()))
            throw std::runtime_error("2.6.5 native instructions require --compile (LMC2), then Lumino 2.6.5");
        w.byte(static_cast<uint8_t>(i.op));
        switch(info(i.op).form){
            case Form::Constant:w.constant(i.value);break;
            case Form::Text:w.text(i.text);break;
            case Form::Count:w.u32(i.count);break;
            case Form::Target:w.u32(i.target);break;
            case Form::TextCount:w.text(i.text);w.u32(i.count);break;
            case Form::TargetCount:w.u32(i.target);w.u32(i.count);break;
            case Form::Names:case Form::TextNames:
                if(info(i.op).form==Form::TextNames)w.text(i.text);
                if(i.names.size()>LIMIT)throw std::runtime_error("Too many names");
                w.u32(uint32_t(i.names.size()));for(auto& x:i.names)w.text(x);break;
            case Form::TextTarget:w.text(i.text);w.u32(i.target);break;
            case Form::TextTargetCount:w.text(i.text);w.u32(i.target);w.u32(i.count);break;
            case Form::TargetPair:w.u32(i.target);w.u32(i.count);break;
            case Form::SwitchTable:
                if(i.cases.size()>LIMIT)throw std::runtime_error("Too many cases");
                w.u32(i.target);w.u32(uint32_t(i.cases.size()));
                for(auto& x:i.cases){w.constant(x.first);w.u32(x.second);}break;
            case Form::None:break;
            case Form::Reserved:throw std::runtime_error("Reserved opcode");
        }
    }
    return w.code;
}
inline Program decode(const Bytes& code){
    Reader r{code};
    for(unsigned char c:std::string("LMCX"))if(r.byte()!=c)throw std::runtime_error("Not an LMCX v1 file");
    if(r.byte()!=1)throw std::runtime_error("Unsupported LMCX version");
    auto n=r.u32();if(n>LIMIT||n>code.size()-r.ip)throw std::runtime_error("Invalid instruction count");
    Program p;p.reserve(n);
    for(uint32_t j=0;j<n;j++){
        Instruction i{};i.op=static_cast<Opcode>(r.byte());
        if(i.op==Opcode::ImportDefault)throw std::runtime_error("IMPORT_DEFAULT is native LMC2 only");
        auto form=info(i.op).form;
        switch(form){
            case Form::Constant:i.value=r.constant();break;
            case Form::Text:i.text=r.text();break;
            case Form::Count:i.count=r.u32();break;
            case Form::Target:i.target=r.u32();break;
            case Form::TextCount:i.text=r.text();i.count=r.u32();break;
            case Form::TargetCount:i.target=r.u32();i.count=r.u32();break;
            case Form::Names:case Form::TextNames:{
                if(form==Form::TextNames)i.text=r.text();
                auto k=r.u32();if(k>LIMIT||k>(code.size()-r.ip)/4)throw std::runtime_error("Invalid name count");
                while(k--)i.names.push_back(r.text());
                break;}
            case Form::TextTarget:i.text=r.text();i.target=r.u32();break;
            case Form::TextTargetCount:i.text=r.text();i.target=r.u32();i.count=r.u32();break;
            case Form::TargetPair:i.target=r.u32();i.count=r.u32();break;
            case Form::SwitchTable:{
                i.target=r.u32();auto k=r.u32();if(k>LIMIT||k>(code.size()-r.ip)/5)throw std::runtime_error("Invalid switch count");
                while(k--){auto v=r.constant();auto dest=r.u32();if(dest>=n)throw std::runtime_error("Invalid jump target");i.cases.emplace_back(std::move(v),dest);}break;}
            case Form::None:break;
            case Form::Reserved:throw std::runtime_error("Reserved opcode: "+std::string(info(i.op).name));
        }
        if(i.count>LIMIT)throw std::runtime_error("Operand count too large");
        if((form==Form::Target||form==Form::TargetCount||form==Form::TextTarget||form==Form::TextTargetCount||form==Form::TargetPair||form==Form::SwitchTable)&&i.target>=n)throw std::runtime_error("Invalid jump target");
        if(form==Form::TargetPair&&i.count>=n)throw std::runtime_error("Invalid jump target");
        p.push_back(std::move(i));
    }
    if(r.ip!=code.size())throw std::runtime_error("Trailing bytes");
    return p;
}
