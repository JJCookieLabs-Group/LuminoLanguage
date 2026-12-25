#pragma once
#include <cstdint>
#include <cstring>
#include <string_view>
#include <limits>
#include <memory>
#include <string>
#include <vector>

// The legacy grouping rule includes every continuation byte after its first
// byte, even for malformed UTF-8. Never silently reinterpret byte strings.
struct CLVSStringIndex {
    struct Data {
        std::vector<uint64_t> tags;
        std::vector<uint32_t> checkpoints;
        std::vector<size_t> wide_checkpoints;
        std::vector<size_t> legacy;
    };
    unsigned char kind=0; // 0=unbuilt, 1=direct bytes, 2=packed, 3=legacy
    size_t length=std::string::npos;
    std::unique_ptr<Data> data;

    static bool continuation(char c){return (static_cast<unsigned char>(c)&0xc0)==0x80;}
    static size_t count(std::string_view s){
        if(s.empty())return 0;
        // Count continuation bytes eight at a time (SWAR) without alignment
        // or architecture assumptions; the first byte always starts a group.
        constexpr uint64_t high=UINT64_C(0x8080808080808080);
        constexpr uint64_t sum=UINT64_C(0x0101010101010101);
        size_t continuations=0,j=0;
        for(;s.size()-j>=8;j+=8){
            uint64_t word;std::memcpy(&word,s.data()+j,sizeof(word));
            uint64_t flags=(word&~(word<<1)&high)>>7;
            continuations+=(flags*sum)>>56;
        }
        for(;j<s.size();++j)continuations+=continuation(s[j]);
        return s.size()-continuations+continuation(s.front());
    }
    void reset(size_t known=std::string::npos){kind=0;length=known;data.reset();}
    size_t size(const std::string& s){if(length==std::string::npos)length=count(s);return length;}
    // A cached length can survive concatenation. A leading continuation
    // byte joins the last group of a nonempty prefix (including malformed UTF-8).
    size_t concat_length(const std::string& left,const std::string& right,CLVSStringIndex& right_index) const{
        if(length==std::string::npos)return std::string::npos;
        if(right.empty())return length;
        return length+right_index.size(right)-(!left.empty()&&continuation(right.front()));
    }
    size_t ascii_append_length(size_t old_bytes,size_t new_bytes)const{
        if(old_bytes==0)return new_bytes;
        return length==std::string::npos?length:length+(new_bytes-old_bytes);
    }
    void build(const std::string& s){
        if(kind)return;
        size(s);
        if(length==s.size()){kind=1;return;}
        auto d=std::make_unique<Data>();
        const size_t blocks=(length-1)/64+1;
        const bool wide=s.size()>std::numeric_limits<uint32_t>::max();
        d->tags.resize(blocks*2);
        if(wide)d->wide_checkpoints.resize(blocks);else d->checkpoints.resize(blocks);
        size_t i=0;
        for(size_t j=0;j<s.size();++i){
            size_t end=j+1;
            while(end<s.size()&&continuation(s[end]))++end;
            const size_t width=end-j;
            if(width>4){
                d=std::make_unique<Data>();
                for(size_t p=0;p<s.size();++p)if(!p||!continuation(s[p]))d->legacy.push_back(p);
                data=std::move(d);kind=3;return;
            }
            if(i%64==0){
                if(wide)d->wide_checkpoints[i/64]=j;
                else d->checkpoints[i/64]=static_cast<uint32_t>(j);
            }
            d->tags[i/32]|=uint64_t(width-1)<<(2*(i%32));
            j=end;
        }
        data=std::move(d);kind=2;
    }
    // Sum 32 two-bit lanes with integer operations (no CPU-specific ISA).
    static size_t prefix(uint64_t word,size_t n){
        if(n==0)return 0;
        if(n<32)word&=(uint64_t(1)<<(2*n))-1;
        word=(word&0x3333333333333333ULL)+((word>>2)&0x3333333333333333ULL);
        word=(word&0x0f0f0f0f0f0f0f0fULL)+((word>>4)&0x0f0f0f0f0f0f0f0fULL);
        return (word*0x0101010101010101ULL)>>56;
    }
    size_t byte_offset(size_t i,size_t bytes)const{
        if(i==length)return bytes;
        if(kind==1)return i;
        if(kind==3)return data->legacy[i];
        const size_t b=i/64,r=i%64;
        size_t off=data->wide_checkpoints.empty()?data->checkpoints[b]:data->wide_checkpoints[b];
        const auto first=data->tags[b*2];
        return off+r+(r<32?prefix(first,r):prefix(first,32)+prefix(data->tags[b*2+1],r-32));
    }
    size_t byte_width(size_t i,size_t bytes)const{
        if(kind==1)return 1;
        if(kind==3)return byte_offset(i+1,bytes)-byte_offset(i,bytes);
        return 1+((data->tags[i/32]>>(2*(i%32)))&3);
    }
    size_t allocated_bytes()const{
        if(!data)return 0;
        return sizeof(Data)+data->tags.capacity()*sizeof(uint64_t)+data->checkpoints.capacity()*sizeof(uint32_t)
            +data->wide_checkpoints.capacity()*sizeof(size_t)+data->legacy.capacity()*sizeof(size_t);
    }
};
