#pragma once
namespace smanip_impl {
inline bool conversion(const string& n){return lumino_data::scalar_method(n)||lumino_data::collection_method(n);}
inline bool legacy(const string& n){return lumino_data::collection_method(n)||has({"len","contains","find","count","upper","lower","trim","strip","startswith","endswith","split","join","replace"},n);}
inline bool supported(const string& n){return legacy(n)||conversion(n)||has({"lstrip","rstrip","reverse","capitalize","swapcase","rfind","removeprefix","removesuffix","isdigit","isalpha","isalnum","isspace","islower","isupper"},n);}
inline void arity(const A& a,size_t lo,size_t hi){if(a.size()<lo||a.size()>hi)throw Error("smanip: incorrect number of arguments");}
inline bool up(unsigned char c){return c>='A'&&c<='Z';}
inline bool low(unsigned char c){return c>='a'&&c<='z';}
inline bool digit(unsigned char c){return c>='0'&&c<='9';}
inline bool space(unsigned char c){return c==' '||c=='\t'||c=='\n'||c=='\r'||c=='\v'||c=='\f';}
inline char upper(unsigned char c){return low(c)?char(c-'a'+'A'):char(c);}
inline char lower(unsigned char c){return up(c)?char(c-'A'+'a'):char(c);}
inline V apply(V v,const string& n,const A& a){
    const string& s=v->s();
    if(conversion(n)){arity(a,0,0);return lumino_data::convert(s,n);}
    if(n=="len"){arity(a,0,0);return integer(iterable(v).size());}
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
    if(n=="reverse"){arity(a,0,0);auto chars=iterable(v);string r;for(auto i=chars.rbegin();i!=chars.rend();++i)r+=(*i)->s();return text(r);}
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
