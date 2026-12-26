#pragma once
// Data-only parser, adapted from the JSON reader in website_api.hpp.
namespace lumino_data {
struct Reader{const string&s;size_t i=0,nodes=0;void ws(){while(i<s.size()&&isspace((unsigned char)s[i]))i++;}bool take(char c){ws();if(i<s.size()&&s[i]==c){i++;return true;}return false;}[[noreturn]]void bad(){throw Error("ValueError: invalid data literal");}unsigned hex4(){unsigned v=0;for(int j=0;j<4;j++){if(i>=s.size())bad();unsigned char c=s[i++];if(c>='0'&&c<='9')v=v*16+c-'0';else if(c>='a'&&c<='f')v=v*16+c-'a'+10;else if(c>='A'&&c<='F')v=v*16+c-'A'+10;else bad();}return v;}
void utf(string& r,unsigned c){if(c<128)r+=char(c);else if(c<2048){r+=char(0xc0|(c>>6));r+=char(0x80|(c&63));}else if(c<65536){r+=char(0xe0|(c>>12));r+=char(0x80|((c>>6)&63));r+=char(0x80|(c&63));}else{r+=char(0xf0|(c>>18));r+=char(0x80|((c>>12)&63));r+=char(0x80|((c>>6)&63));r+=char(0x80|(c&63));}}
string str(){ws();if(i>=s.size()||(s[i]!='"'&&s[i]!='\''))bad();char q=s[i++];string r;while(i<s.size()){unsigned char c=s[i++];if(c==q)return r;if(c<32)bad();if(c!='\\'){r+=char(c);continue;}if(i==s.size())bad();c=s[i++];switch(c){case '"':case '\'':case '\\':case '/':r+=char(c);break;case 'b':r+='\b';break;case 'f':r+='\f';break;case 'n':r+='\n';break;case 'r':r+='\r';break;case 't':r+='\t';break;case 'u':{unsigned u=hex4();if(u>=0xd800&&u<=0xdbff){if(s.compare(i,2,"\\u")!=0)bad();i+=2;unsigned low=hex4();if(low<0xdc00||low>0xdfff)bad();u=0x10000+((u-0xd800)<<10)+(low-0xdc00);}else if(u>=0xdc00&&u<=0xdfff)bad();utf(r,u);break;}default:bad();}}bad();}
V value(int d=0){if(d>64||++nodes>10000)bad();ws();if(i==s.size())bad();if(s[i]=='"'||s[i]=='\'')return text(str());if(take('{')){if(take('}'))return val("dct");auto first=value(d+1);if(take(':')){auto v=val("dct");while(true){dictput(v,first,value(d+1));if(take('}'))return v;if(!take(','))bad();if(take('}'))return v;first=value(d+1);if(!take(':'))bad();}}A a{first};while(!take('}')){if(!take(','))bad();if(take('}'))break;auto x=value(d+1);if(none_of(a.begin(),a.end(),[&](V y){return equal(x,y);}))a.push_back(x);}return arr(a,"set");}if(s[i]=='['||s[i]=='('){char close=s[i++]=='['?']':')';A a;if(!take(close)){while(true){a.push_back(value(d+1));if(take(close))break;if(!take(','))bad();if(take(close))break;}}return arr(a,close==']'?"lst":"tuple");}for(string k:{"true","false","null","TRUE","FALSE","VOID","NULL","True","False","None"})if(s.compare(i,k.size(),k)==0){i+=k.size();return k=="null"||k=="NULL"||k=="VOID"||k=="None"?val():make_lumino_bool(k=="true"||k=="TRUE"||k=="True");}size_t b=i;if(s[i]=='-'||s[i]=='+')i++;if(i==s.size())bad();if(s[i]=='0')i++;else{if(s[i]<'1'||s[i]>'9')bad();while(i<s.size()&&isdigit((unsigned char)s[i]))i++;}bool f=false;if(i<s.size()&&s[i]=='.'){f=true;i++;size_t j=i;while(i<s.size()&&isdigit((unsigned char)s[i]))i++;if(j==i)bad();}if(i<s.size()&&(s[i]=='e'||s[i]=='E')){f=true;i++;if(i<s.size()&&(s[i]=='+'||s[i]=='-'))i++;size_t j=i;while(i<s.size()&&isdigit((unsigned char)s[i]))i++;if(i==j)bad();}auto n=s.substr(b,i-b);if(n.size()>4096)bad();if(!f)return integer(parseint(n));double x=parse_float(n);if(!isfinite(x))bad();return num(x);}
V parse(){if(s.size()>1024*1024)bad();auto v=value();ws();if(i!=s.size())bad();return v;}};
inline bool scalar_method(const string& n){return n=="int"||n=="float"||n=="bool"||n=="str"||n=="string"||n=="byte"||n=="char";}
inline bool collection_method(const string& n){return n=="dict"||n=="dct"||n=="list"||n=="lst"||n=="tuple"||n=="set"||n=="bytes"||n=="complex"||n=="value";}
inline V convert(const string& s,const string& n){
 if(n=="str"||n=="string")return text(s);
 if(n=="char")return check(text(s),"char");
 auto v=Reader{s}.parse();if(n=="value")return v;
 if(n=="bool"&&v->k()=="int"&&(v->i()==0||v->i()==1))return make_lumino_bool(v->i()==1);
 if(n=="float"){auto r=check(v,n);if(!isfinite(r->d()))throw Error("ValueError: float overflow");return r;}
 if(n=="int"||n=="bool"||n=="byte")return check(v,n);
 if(n=="dict"||n=="dct")return check(v,"dct");
 if(n=="complex"){auto r=val("complex");if(numeric(v))r->z()=complex<double>(real(v));else if((v->k()=="tuple"||v->k()=="lst")&&clvs_sequence(v).size()==2)r->z()=complex<double>(real(clvs_sequence(v)[0]),real(clvs_sequence(v)[1]));else throw Error("ValueError: complex expects a number or pair");if(!isfinite(r->z().real())||!isfinite(r->z().imag()))throw Error("ValueError: complex overflow");return r;}
 if(n=="list"||n=="lst"||n=="tuple"||n=="set"||n=="bytes"){
  if(n=="set"&&v->k()=="dct"&&v->dict().empty())return arr({},"set");
  if(v->k()!="lst"&&v->k()!="tuple"&&v->k()!="set")throw Error("ValueError: expected a collection");
  if(n=="bytes"){vector<unsigned char> raw;auto items=clvs_sequence(v);raw.reserve(items.size());for(const auto& x:items){check(x,"byte");raw.push_back(static_cast<unsigned char>(small(x)));}return packed_bytes(std::move(raw));}
  if(n=="set"){auto a=val("set");for(const auto& x:clvs_sequence(v))clvs_set_add(a,x);return a;}
  return arr(clvs_sequence(v).copy(),n=="tuple"?"tuple":"lst");
 }
 throw Error("unknown conversion");
}
}
