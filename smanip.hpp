#pragma once
namespace smanip_impl {
inline bool conversion(const string& n){return lumino_data::scalar_method(n)||lumino_data::collection_method(n);}
inline bool legacy(const string& n){return lumino_data::collection_method(n)||has({"len","contains","find","count","upper","lower","trim","strip","startswith","endswith","split","join","replace"},n);}
inline bool supported(const string& n){return legacy(n)||conversion(n)||has({"encode","lstrip","rstrip","reverse","capitalize","swapcase","rfind","removeprefix","removesuffix","isdigit","isalpha","isalnum","isspace","islower","isupper"},n);}
inline void arity(const A& a,size_t lo,size_t hi){if(a.size()<lo||a.size()>hi)throw Error("smanip: incorrect number of arguments");}
inline bool up(unsigned char c){return c>='A'&&c<='Z';}
inline bool low(unsigned char c){return c>='a'&&c<='z';}
inline bool digit(unsigned char c){return c>='0'&&c<='9';}
inline bool space(unsigned char c){return c==' '||c=='\t'||c=='\n'||c=='\r'||c=='\v'||c=='\f';}
inline char upper(unsigned char c){return low(c)?char(c-'a'+'A'):char(c);}
inline char lower(unsigned char c){return up(c)?char(c-'A'+'a'):char(c);}

// Encoding works on UTF-8 string storage. Text codecs validate Unicode scalar values.
inline string encoding_name(string s){
    string r;for(unsigned char c:s){if(c!='-'&&c!='_')r+=lower(c);}return r;
}
inline unsigned next_scalar(const string& s,size_t& pos){
    size_t start=pos;
    auto bad=[&](){throw Error("UnicodeError: smanip.encode invalid UTF-8 at byte "+to_string(start));};
    unsigned c=static_cast<unsigned char>(s[pos++]);
    if(c<128)return c;
    unsigned cp=0,min_cp=0,n=0;
    if(c>=0xc2&&c<=0xdf){cp=c&31;n=1;min_cp=0x80;}
    else if(c>=0xe0&&c<=0xef){cp=c&15;n=2;min_cp=0x800;}
    else if(c>=0xf0&&c<=0xf4){cp=c&7;n=3;min_cp=0x10000;}
    else bad();
    if(s.size()-pos<n)bad();
    for(unsigned i=0;i<n;++i){unsigned b=static_cast<unsigned char>(s[pos++]);if((b&0xc0)!=0x80)bad();cp=(cp<<6)|(b&63);}
    if(cp<min_cp||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))bad();
    return cp;
}
// Shared byte-to-text codec for generic and typed VM paths. Destination must not alias source.
inline void encode_base64_text(const string& s,string& out,bool url){
        const char* alphabet=!url?"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/":"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
        const size_t groups=s.size()/3, tail=s.size()%3;
        if(groups+(tail!=0)>out.max_size()/4)throw Error("encoded string too large");
        out.resize(4*(groups+(tail!=0)));
        size_t i=0,j=0;
        for(;i<groups*3;i+=3,j+=4){
            const unsigned x=static_cast<unsigned char>(s[i]), y=static_cast<unsigned char>(s[i+1]), z=static_cast<unsigned char>(s[i+2]);
            out[j]=alphabet[x>>2];out[j+1]=alphabet[((x&3)<<4)|(y>>4)];
            out[j+2]=alphabet[((y&15)<<2)|(z>>6)];out[j+3]=alphabet[z&63];
        }
        if(tail){
            const unsigned x=static_cast<unsigned char>(s[i]),y=tail==2?static_cast<unsigned char>(s[i+1]):0;
            out[j]=alphabet[x>>2];out[j+1]=alphabet[((x&3)<<4)|(y>>4)];
            out[j+2]=tail==2?alphabet[(y&15)<<2]:'=';out[j+3]='=';
        }

}
inline void encode_hex_text(const string& s,string& out){
    const char* digits="0123456789abcdef";
    if(s.size()>out.max_size()/2)throw Error("encoded string too large");
    out.resize(s.size()*2);size_t i=0;
    for(unsigned char c:s){out[i++]=digits[c>>4];out[i++]=digits[c&15];}
}
inline V encode(const string& s,const A& a){
    arity(a,1,1);
    if(a[0]->k()!="string")throw Error("TypeError: smanip.encode expects an encoding name (string)");
    const string name=encoding_name(a[0]->sread());
    if(name=="base64"||name=="base64url"){
        string out;encode_base64_text(s,out,name=="base64url");return text(std::move(out));
    }
    if(name=="hex"||name=="base16"){
        string out;encode_hex_text(s,out);return text(std::move(out));
    }
    bool utf8=name=="utf8"||name=="utf8sig",ascii=name=="ascii"||name=="usascii",latin=name=="latin1"||name=="iso88591";
    bool utf16=name=="utf16"||name=="utf16le"||name=="utf16be";
    bool utf32=name=="utf32"||name=="utf32le"||name=="utf32be";
    if(!utf8&&!ascii&&!latin&&!utf16&&!utf32)throw Error("ValueError: smanip.encode unknown encoding '"+a[0]->sread()+"'");
    vector<unsigned char> out;
    auto byte=[&](unsigned b){out.push_back(static_cast<unsigned char>(b&255));};
    auto unit=[&](unsigned u,unsigned width,bool be){
        for(unsigned j=0;j<width;++j)byte(u>>(8*(be?width-1-j:j)));
    };
    bool be=name=="utf16be"||name=="utf32be";
    if(name=="utf8sig"){byte(0xef);byte(0xbb);byte(0xbf);}
    if(name=="utf16")unit(0xfeff,2,false);
    if(name=="utf32")unit(0xfeff,4,false);
    for(size_t i=0;i<s.size();){
        size_t start=i;unsigned cp=next_scalar(s,i);
        if(utf8){for(size_t j=start;j<i;++j)byte(static_cast<unsigned char>(s[j]));}
        else if(ascii||latin){
            if(cp>(ascii?127u:255u))throw Error("UnicodeError: smanip.encode character at UTF-8 byte "+to_string(start)+" cannot be represented in "+a[0]->sread());
            byte(cp);
        }else if(utf16){
            if(cp<=0xffff)unit(cp,2,be);
            else{cp-=0x10000;unit(0xd800+(cp>>10),2,be);unit(0xdc00+(cp&1023),2,be);}
        }else unit(cp,4,be);
    }
    return packed_bytes(std::move(out));
}

inline V apply(V v,const string& n,const A& a){
    const string& s=v->sread();
    if(n=="encode")return encode(s,a);
    if(conversion(n)){arity(a,0,0);return lumino_data::convert(s,n);}
    if(n=="len"){arity(a,0,0);return integer(string_group_count(s));}
    if(n=="contains"||n=="find"||n=="rfind"||n=="count"||n=="startswith"||n=="endswith"||n=="removeprefix"||n=="removesuffix"){
        arity(a,1,1);auto x=stringval(a[0]);
        if(n=="contains")return make_lumino_bool(s.find(x)!=string::npos);
        if(n=="find"||n=="rfind"){auto p=n=="find"?s.find(x):s.rfind(x);return p==string::npos?integer(-1):integer(p);}
        if(n=="count"){if(x.empty())return integer(s.size()+1);size_t p=0,c=0;while((p=s.find(x,p))!=string::npos){++c;p+=x.size();}return integer(c);}
        bool prefix=n=="startswith"||n=="removeprefix";bool match=s.size()>=x.size()&&s.compare(prefix?0:s.size()-x.size(),x.size(),x)==0;
        if(n=="startswith"||n=="endswith")return make_lumino_bool(match);
        return text(!match?s:prefix?s.substr(x.size()):s.substr(0,s.size()-x.size()));
    }
    if(n=="trim"||n=="strip"||n=="lstrip"||n=="rstrip"){
        arity(a,0,0);auto p=n=="rstrip"?0:s.find_first_not_of(" \t\r\n");if(p==string::npos)return text("");auto q=n=="lstrip"?s.size():s.find_last_not_of(" \t\r\n");if(q==string::npos)return text("");return text(s.substr(p,n=="lstrip"?s.size()-p:q-p+1));
    }
    if(n=="upper"||n=="lower"||n=="capitalize"||n=="swapcase"){
        arity(a,0,0);string r=s;for(size_t i=0;i<r.size();++i){unsigned char c=r[i];r[i]=n=="upper"?upper(c):n=="lower"?lower(c):n=="capitalize"?(i==0?upper(c):lower(c)):(up(c)?lower(c):upper(c));}return text(r);
    }
    if(n=="reverse"){arity(a,0,0);auto chars=iterable(v);string r;for(auto i=chars.rbegin();i!=chars.rend();++i)r+=(*i)->sread();return text(r);}
    if(n=="isdigit"||n=="isalpha"||n=="isalnum"||n=="isspace"||n=="islower"||n=="isupper"){
        arity(a,0,0);if(s.empty())return make_lumino_bool(false);bool seen=false;for(unsigned char c:s){bool u=up(c),l=low(c),d=digit(c);if(n=="islower"||n=="isupper"){if((n=="islower"&&u)||(n=="isupper"&&l))return make_lumino_bool(false);seen|=u||l;continue;}if(!(n=="isdigit"?d:n=="isalpha"?(u||l):n=="isalnum"?(u||l||d):space(c)))return make_lumino_bool(false);}return make_lumino_bool(n=="islower"||n=="isupper"?seen:true);
    }
    if(n=="split"){arity(a,0,1);A r;if(a.empty()){istringstream input(s);string x;while(input>>x)r.push_back(text(x));}else{string x=stringval(a[0]);if(x.empty())throw Error("empty separator");size_t p=0,q;while((q=s.find(x,p))!=string::npos){r.push_back(text(s.substr(p,q-p)));p=q+x.size();}r.push_back(text(s.substr(p)));}return arr(r);}
    if(n=="join"){arity(a,1,1);string r;bool first=true;for(auto& x:iterable(a[0])){if(!first)r+=s;first=false;r+=stringval(x);}return text(r);}
    if(n=="replace"){arity(a,2,2);string r=s,x=stringval(a[0]),y=stringval(a[1]);if(x.empty())throw Error("empty replacement pattern unsupported");size_t p=0;while((p=r.find(x,p))!=string::npos){r.replace(p,x.size(),y);p+=y.size();}return text(r);}
    throw Error("smanip: unknown method "+n);
}
inline V bind(V v,const string& n){if(!supported(n))throw Error("smanip: unknown method "+n);return native([v,n](A a){return apply(v,n,a);});}
}
