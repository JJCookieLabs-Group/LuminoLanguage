#include "clvs_string_index.hpp"
#include <iostream>
#include <random>
#include <stdexcept>
static void require(bool b){if(!b)throw std::runtime_error("compact string index mismatch");}
static void check(const std::string& s){
    std::vector<size_t> expected;
    for(size_t j=0;j<s.size();++j)if(j==0||(static_cast<unsigned char>(s[j])&0xc0)!=0x80)expected.push_back(j);
    expected.push_back(s.size());
    CLVSStringIndex index;
    require(index.size(s)==expected.size()-1);
    index.build(s);
    for(size_t i=0;i<expected.size();++i){
        require(index.byte_offset(i,s.size())==expected[i]);
        if(i+1<expected.size())require(index.byte_width(i,s.size())==expected[i+1]-expected[i]);
    }
    if(index.length==s.size())require(index.kind==1&&index.allocated_bytes()==0);
}
int main(){
    check("");check("abcdef");check("é漢🙂");check("é");check(std::string("x")+std::string(9,char(0x80))+"y");
    check(std::string(4,char(0x80))+"x");check(std::string(1,'\0'));
    std::mt19937 rng(12345);
    const std::string chars[]={"a","é","漢","🙂"};
    for(int n=0;n<200;++n){
        std::string s;for(int i=0;i<n;++i)s+=chars[rng()%4];check(s);
        std::string bytes;for(int i=0;i<n;++i)bytes+=char(rng()%256);check(bytes);
    }
    // Cross-boundary grouping, positional index invalidation and self-append.
    for(int trial=0;trial<10000;++trial){
        std::string a,b;
        for(int i=0,n=rng()%100;i<n;++i)a+=char(rng()%256);
        for(int i=0,n=rng()%100;i<n;++i)b+=char(rng()%256);
        CLVSStringIndex left,right;
        left.build(a);
        const size_t predicted=left.concat_length(a,b,right);
        auto combined=a+b;
        left.reset(predicted);
        require(left.size(combined)==CLVSStringIndex::count(combined));
        left.build(combined);
        for(size_t j=0,k=0;j<combined.size();++j)
            if(!j||!CLVSStringIndex::continuation(combined[j]))
                require(left.byte_offset(k++,combined.size())==j);
        const auto self=left.concat_length(combined,combined,left);
        require(self==CLVSStringIndex::count(combined+combined));
        const auto ascii=left.ascii_append_length(combined.size(),combined.size()+3);
        require(ascii==CLVSStringIndex::count(combined+"123"));
    }
    std::string large;for(int i=0;i<1000000;++i)large+=chars[rng()%4];
    check(large);CLVSStringIndex index;index.build(large);
    require(index.kind==2);
    require(index.allocated_bytes()<313000);
    std::cout<<"1000000 groups: "<<index.allocated_bytes()<<" allocated index bytes (including Data)\n";
    index.reset();large+="🙂";index.build(large);require(index.length==1000001);
    require(index.byte_width(1000000,large.size())==4);
    std::cout<<"PASS compact UTF-8 indexing\n";
}
