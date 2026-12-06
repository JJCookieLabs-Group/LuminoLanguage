#define BOOST_BIND_GLOBAL_PLACEHOLDERS
#include <boost/property_tree/ptree.hpp>
#include <boost/property_tree/json_parser.hpp>
#include "lpm_paths.hpp"
#include <array>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <regex>
#include <set>
#include <map>
#include <random>
#include <algorithm>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#else
#include <curl/curl.h>
#include <openssl/evp.h>
#endif
using namespace std;
using boost::property_tree::ptree;
namespace fs=std::filesystem;
constexpr size_t limit=8*1024*1024;
const string engine="2.3-dev1";
const string remote="https://raw.githubusercontent.com/LuminoLanguage/LuminoPackageRegistry/main";
[[noreturn]] void fail(string s){throw runtime_error(s);}
string lower(string s){for(auto&c:s)c=char(tolower((unsigned char)c));return s;}
void namecheck(string n){static const set<string> reserved={"lumlan","math","random","time","filemgr","lumwebsite","con","prn","aux","nul","com1","com2","com3","com4","com5","com6","com7","com8","com9","lpt1","lpt2","lpt3","lpt4","lpt5","lpt6","lpt7","lpt8","lpt9"};if(!regex_match(n,regex("[A-Za-z][A-Za-z0-9_]{0,63}"))||reserved.count(lower(n)))fail("Invalid or reserved package: "+n);}
void vercheck(string v){if(!regex_match(v,regex("(0|[1-9][0-9]{0,5})\\.(0|[1-9][0-9]{0,5})\\.(0|[1-9][0-9]{0,5})")))fail("Invalid version: "+v);}
string read(fs::path p){ifstream f(p,ios::binary);if(!f)fail("Cannot read "+p.u8string());string s;array<char,8192>b;while(f){f.read(b.data(),b.size());s.append(b.data(),size_t(f.gcount()));if(s.size()>limit)fail("File too large");}if(f.bad())fail("Read failed");return s;}
void write(fs::path p,string s){ofstream f(p,ios::binary|ios::trunc);f.write(s.data(),s.size());f.close();if(!f)fail("Write failed");}
ptree json(string s){istringstream i(s);ptree t;boost::property_tree::read_json(i,t);return t;}
string jsonout(ptree t){ostringstream o;boost::property_tree::write_json(o,t);return o.str();}
const ptree& field(const ptree&t,string k){for(auto&x:t)if(x.first==k)return x.second;fail("Missing field: "+k);}
string scalar(const ptree&t,string k){auto&v=field(t,k);if(!v.empty())fail("Invalid field: "+k);return v.data();}
void unique(const ptree&t){set<string>k;for(auto&e:t)if(e.first.empty()||!k.insert(e.first).second)fail("Invalid or duplicate JSON key");}
string hash256(const string&s){array<unsigned char,32>b{};
#ifdef _WIN32
 BCRYPT_ALG_HANDLE h=nullptr;if(BCryptOpenAlgorithmProvider(&h,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)fail("SHA-256 unavailable");auto st=BCryptHash(h,nullptr,0,reinterpret_cast<PUCHAR>(const_cast<char*>(s.data())),ULONG(s.size()),b.data(),ULONG(b.size()));BCryptCloseAlgorithmProvider(h,0);if(st<0)fail("SHA-256 failed");
#else
 unsigned int n=0;if(!EVP_Digest(s.data(),s.size(),b.data(),&n,EVP_sha256(),nullptr)||n!=32)fail("SHA-256 failed");
#endif
 ostringstream o;for(auto v:b)o<<hex<<setw(2)<<setfill('0')<<int(v);return o.str();}
#ifdef _WIN32
struct Http{HINTERNET h;explicit Http(HINTERNET v):h(v){if(!v)fail("WinHTTP failed");}~Http(){WinHttpCloseHandle(h);}Http(const Http&)=delete;};
string download(string url){wstring w(url.begin(),url.end());URL_COMPONENTS u{};u.dwStructSize=sizeof(u);u.dwHostNameLength=DWORD(-1);u.dwUrlPathLength=DWORD(-1);if(!WinHttpCrackUrl(w.c_str(),DWORD(w.size()),0,&u)||u.nScheme!=INTERNET_SCHEME_HTTPS)fail("HTTPS required");wstring host(u.lpszHostName,u.dwHostNameLength),path(u.lpszUrlPath,u.dwUrlPathLength);Http session(WinHttpOpen(L"Lumino-LPM/0.1",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0));WinHttpSetTimeouts(session.h,10000,10000,10000,10000);Http conn(WinHttpConnect(session.h,host.c_str(),u.nPort,0));Http req(WinHttpOpenRequest(conn.h,L"GET",path.c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE));DWORD policy=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;if(!WinHttpSetOption(req.h,WINHTTP_OPTION_REDIRECT_POLICY,&policy,sizeof(policy)))fail("Cannot disable redirects");if(!WinHttpSendRequest(req.h,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0)||!WinHttpReceiveResponse(req.h,nullptr))fail("HTTPS request failed");DWORD status=0,size=sizeof(status);if(!WinHttpQueryHeaders(req.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&status,&size,WINHTTP_NO_HEADER_INDEX)||status!=200)fail("HTTP "+to_string(status));string s;array<char,8192>b;for(;;){DWORD n=0;if(!WinHttpReadData(req.h,b.data(),DWORD(b.size()),&n))fail("Read failed");if(!n)break;if(s.size()+n>limit)fail("Download too large");s.append(b.data(),n);}return s;}
#else
size_t receive(char*p,size_t a,size_t b,void*d){auto&s=*static_cast<string*>(d);if(a&&b>limit/a)return 0;size_t n=a*b;if(n>limit-s.size())return 0;try{s.append(p,n);}catch(...){return 0;}return n;}
string download(string url){CURL*c=curl_easy_init();if(!c)fail("curl initialization failed");string s;curl_easy_setopt(c,CURLOPT_URL,url.c_str());curl_easy_setopt(c,CURLOPT_PROTOCOLS_STR,"https");curl_easy_setopt(c,CURLOPT_FOLLOWLOCATION,0L);curl_easy_setopt(c,CURLOPT_CONNECTTIMEOUT,10L);curl_easy_setopt(c,CURLOPT_TIMEOUT,30L);curl_easy_setopt(c,CURLOPT_USERAGENT,"Lumino-LPM/0.1");curl_easy_setopt(c,CURLOPT_WRITEFUNCTION,receive);curl_easy_setopt(c,CURLOPT_WRITEDATA,&s);auto code=curl_easy_perform(c);long status=0;curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&status);curl_easy_cleanup(c);if(code!=CURLE_OK||status!=200)fail("Registry request failed: HTTP "+to_string(status)+" "+curl_easy_strerror(code));return s;}
#endif
string fetch(string rel){auto p=getenv("LPM_REGISTRY");string r=p&&*p?p:remote;if(r.rfind("https://",0)==0){while(r.back()=='/')r.pop_back();return download(r+"/"+rel);}if(r.find("://")!=string::npos)fail("Use HTTPS or a local registry directory");return read(fs::u8path(r)/fs::u8path(rel));}
struct Package{string name,version,source,raw;map<string,string>deps;};
Package parse(string raw){auto t=json(raw);unique(t);if(scalar(t,"format")!="lmpkg-1"||scalar(t,"lumino")!=engine)fail("Incompatible package format or engine");Package p{scalar(t,"name"),scalar(t,"version"),scalar(t,"source"),raw,{}};namecheck(p.name);vercheck(p.version);if(p.source.empty()||p.source.find('\0')!=string::npos)fail("Invalid source");if(auto d=t.get_child_optional("dependencies")){unique(*d);if(!d->data().empty())fail("Invalid dependencies");for(auto&e:*d){namecheck(e.first);if(!e.second.empty())fail("Invalid dependency");vercheck(e.second.data());p.deps.emplace(e.first,e.second.data());}}return p;}
fs::path store(){return lpm_paths::home()/"packages";}
fs::path dir(string n){namecheck(n);return store()/n;}
bool present(string n){return fs::exists(dir(n));}
Package installed(string n){auto d=dir(n);auto p=parse(read(d/"package.lmpkg"));if(p.name!=n||p.source!=read(d/(n+".lmno"))||read(d/"sha256")!=hash256(p.raw)+"\n")fail("Installed package damaged: "+n);return p;}
vector<string> names(){vector<string>a;if(fs::is_directory(store()))for(auto&e:fs::directory_iterator(store()))if(e.is_directory()&&e.path().filename().u8string().front()!='.')a.push_back(e.path().filename().u8string());sort(a.begin(),a.end());return a;}
void commit(Package p){fs::create_directories(store());for(auto&n:names())if(lower(n)==lower(p.name)&&n!=p.name)fail("Case collision");auto dst=dir(p.name);if(fs::is_symlink(dst))fail("Symlink package directory");auto stage=store()/(".stage-"+to_string(random_device{}())+"-"+to_string(random_device{}()));if(!fs::create_directory(stage))fail("Staging failed");auto backup=stage/"backup",ready=stage/"ready";try{fs::create_directory(ready);write(ready/(p.name+".lmno"),p.source);write(ready/"package.lmpkg",p.raw);write(ready/"sha256",hash256(p.raw)+"\n");if(fs::exists(dst))fs::rename(dst,backup);try{fs::rename(ready,dst);}catch(...){if(fs::exists(backup))fs::rename(backup,dst);throw;}fs::remove_all(stage);}catch(...){if(!fs::exists(backup))fs::remove_all(stage);throw;}cout<<"Installed "<<p.name<<" "<<p.version<<"\n";}
struct Resolver{ptree idx;map<string,string>selected;set<string>active;vector<Package>plan;Resolver(){auto t=json(fetch("registry.json"));unique(t);if(scalar(t,"format")!="lpr-1")fail("Invalid registry format");idx=field(t,"packages");unique(idx);}const ptree&info(string n){namecheck(n);return field(idx,n);}string latest(string n){auto v=scalar(info(n),"latest");vercheck(v);return v;}void resolve(string n,string v=""){namecheck(n);if(v.empty())v=latest(n);vercheck(v);if(active.count(n))fail("Dependency cycle: "+n);if(selected.count(n)){if(selected[n]!=v)fail("Dependency conflict: "+n);return;}if(selected.size()>=128)fail("Too many dependencies");selected[n]=v;active.insert(n);auto expected=scalar(field(field(info(n),"versions"),v),"sha256");auto raw=fetch("packages/"+n+"/"+v+".lmpkg");if(hash256(raw)!=expected)fail("SHA-256 mismatch: "+n);auto p=parse(raw);if(p.name!=n||p.version!=v)fail("Package identity mismatch");for(auto&d:p.deps)resolve(d.first,d.second);plan.push_back(p);active.erase(n);}};
void apply(const vector<Package>&plan){map<string,Package> all;for(auto&n:names())all.emplace(n,installed(n));for(auto&p:plan)all.insert_or_assign(p.name,p);set<string> folded;for(auto&i:all){if(!folded.insert(lower(i.first)).second)fail("Case collision");for(auto&d:i.second.deps)if(!all.count(d.first)||all.at(d.first).version!=d.second)fail("Dependency conflict: "+i.first+" requires "+d.first+"@"+d.second);}for(auto&p:plan)commit(p);}
void verify(string n){auto p=installed(n);for(auto&d:p.deps)if(!present(d.first)||installed(d.first).version!=d.second)fail("Dependency mismatch: "+n);cout<<n<<" "<<p.version<<" OK\n";}
int main(int argc,char**argv){try{vector<string>a(argv+1,argv+argc);if(a.empty()||a[0]=="help"||a[0]=="--help"){cout<<"LPM 0.1 preview\ninstall NAME[@VERSION] | install FILE.lmpkg | uninstall NAME | update NAME|--all | search [NAME] | info NAME | list | verify [NAME] | init NAME | build | --version\n";return 0;}auto c=a[0];if(c=="--version"){cout<<"LPM 0.1.0-dev1 (C++17)\n";return 0;}if(c=="list"&&a.size()==1){for(auto&n:names())cout<<n<<" "<<installed(n).version<<"\n";return 0;}if(c=="verify"&&a.size()<=2){if(a.size()==2)verify(a[1]);else for(auto&n:names())verify(n);return 0;}if(c=="uninstall"&&a.size()==2){auto n=a[1];if(!present(n))fail("Not installed");for(auto&o:names())if(o!=n&&installed(o).deps.count(n))fail("Required by "+o);fs::remove_all(dir(n));cout<<"Uninstalled "<<n<<"\n";return 0;}if(c=="init"&&a.size()==2){namecheck(a[1]);auto d=fs::u8path(a[1]);if(!fs::create_directory(d))fail("Project exists");ptree t;t.put("format","lmpkg-1");t.put("name",a[1]);t.put("version","0.1.0");t.put("lumino",engine);write(d/"package.json",jsonout(t));write(d/(a[1]+".lmno"),"addm //lumlan//\nlumlan.init()\nlumlan.defin(\"hello\",(),VOID):{lumlan.cprint(\"Hello!\\n\")}\n");return 0;}if(c=="build"&&a.size()==1){auto t=json(read("package.json"));unique(t);auto n=scalar(t,"name");namecheck(n);t.put("source",read(n+".lmno"));auto p=parse(jsonout(t));auto f=p.name+"-"+p.version+".lmpkg";if(fs::exists(f))fail("Output exists");write(f,p.raw);cout<<f<<"\nSHA-256: "<<hash256(p.raw)<<"\n";return 0;}if(c=="install"&&a.size()==2){if(fs::path(a[1]).extension()==".lmpkg"){cout<<"Local package: no remote authenticity check\n";apply({parse(read(fs::u8path(a[1])))});return 0;}Resolver r;auto pos=a[1].find('@');r.resolve(a[1].substr(0,pos),pos==string::npos?"":a[1].substr(pos+1));apply(r.plan);return 0;}if(c=="update"&&a.size()==2){Resolver r;auto ns=a[1]=="--all"?names():vector<string>{a[1]};for(auto&n:ns){if(!present(n))fail("Not installed");r.resolve(n);}apply(r.plan);return 0;}if(c=="search"&&a.size()<=2){Resolver r;for(auto&i:r.idx)if(a.size()==1||lower(i.first).find(lower(a[1]))!=string::npos)cout<<i.first<<" "<<r.latest(i.first)<<" "<<i.second.get<string>("description","")<<"\n";return 0;}if(c=="info"&&a.size()==2){Resolver r;cout<<jsonout(r.info(a[1]));return 0;}fail("Unknown command or invalid arguments");}catch(const exception&e){cerr<<"LPMError: "<<e.what()<<"\n";return 1;}}
