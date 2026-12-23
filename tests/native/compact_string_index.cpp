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
    std::string large;for(int i=0;i<1000000;++i)large+=chars[rng()%4];
    check(large);CLVSStringIndex index;index.build(large);
    require(index.kind==2);
    require(index.allocated_bytes()<313000);
    std::cout<<"1000000 groups: "<<index.allocated_bytes()<<" allocated index bytes (including Data)\n";
    index.reset();large+="🙂";index.build(large);require(index.length==1000001);
    require(index.byte_width(1000000,large.size())==4);
    std::cout<<"PASS compact UTF-8 indexing\n";
}
