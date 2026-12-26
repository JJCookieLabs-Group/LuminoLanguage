#define BOOST_BIND_GLOBAL_PLACEHOLDERS
#include <boost/property_tree/ptree.hpp>
#include <boost/property_tree/json_parser.hpp>
#include "lpm_paths.hpp"
#include "native_abi.hpp"
#include "lpr_versions.hpp"
#include <optional>
#include <array>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <regex>
#include <set>
#include <map>
#include <random>
#include "systcm_process.hpp"
#include <algorithm>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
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
const string engine="2.3-dev1"; // legacy package format tag, not runtime version
// LPM is independently versioned. Resolve the real sibling runtime lazily,
// with no shell and no PATH search: the package store must match that runtime.
const string& runtime_version(){
    static const string version=[]{
#ifdef _WIN32
        const auto name="lumino.exe";
#else
        const auto name="lumino";
#endif
        auto root=lpm_paths::installation_root();
        if(root.empty())throw runtime_error("Cannot determine LPM installation path");
        auto exe=fs::absolute(root/name);
        if(!fs::is_regular_file(exe))throw runtime_error("Lumino runtime not found beside LPM. Install LPM in the same directory as Lumino.");
        auto r=systcm_process::run(lpm_paths::utf8(exe),{"--version"},5000,"",false);
        if(r.code!=0||r.timed_out||r.out_truncated)throw runtime_error("Cannot query Lumino runtime version");
        smatch m;
        if(!regex_search(r.out,m,regex("^Lumino ([0-9]+\\.[0-9]+\\.[0-9]+)([ \r\n]|$)")))throw runtime_error("Unrecognized Lumino runtime version");
        string v=m[1].str();
        if(v.rfind("2.6.",0)!=0)throw runtime_error("This LPM supports Lumino 2.6.x only; detected "+v);
        return v;
    }();
    return version;
}
// Windows CRT narrow argv/getenv use the active code page, not UTF-8.
// Always consume the real Unicode command line and environment in LPM.
#ifdef _WIN32
string utf8_text(const wstring& v){
    if(v.empty())return "";
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,v.data(),int(v.size()),nullptr,0,nullptr,nullptr);
    if(!n)throw runtime_error("Invalid Unicode argument/environment");
    string out(size_t(n),'\0');
    if(!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,v.data(),int(v.size()),out.data(),n,nullptr,nullptr))throw runtime_error("Unicode conversion failed");
    return out;
}
#endif
string lpm_env(const char* key){
#ifdef _WIN32
    wstring k(key,key+strlen(key));
    DWORD n=GetEnvironmentVariableW(k.c_str(),nullptr,0);
    if(!n)return "";
    wstring out(n,L'\0');DWORD got=GetEnvironmentVariableW(k.c_str(),out.data(),n);
    if(got>=n)throw runtime_error("Environment changed while reading");
    out.resize(got);return utf8_text(out);
#else
    auto p=getenv(key);return p?p:"";
#endif
}
vector<string> lpm_args(int argc,char**argv){
#ifdef _WIN32
    int n=0;auto args=CommandLineToArgvW(GetCommandLineW(),&n);
    if(!args)throw runtime_error("Cannot read command line");
    vector<string> result;
    try{for(int i=1;i<n;i++)result.push_back(utf8_text(args[i]));}catch(...){LocalFree(args);throw;}
    LocalFree(args);return result;
#else
    return vector<string>(argv+1,argv+argc);
#endif
}
const string remote="https://raw.githubusercontent.com/LuminoLanguage/LuminoPackageRegistry/main";
[[noreturn]] void fail(string s){throw runtime_error(s);}
string lower(string s){for(auto&c:s)c=char(tolower((unsigned char)c));return s;}
void namecheck(string n){static const set<string> reserved={"lumlan","pkgextension","console","multitasks","math","random","time","filemgr","os","systcm","smanip","rescon","con","prn","aux","nul","com1","com2","com3","com4","com5","com6","com7","com8","com9","lpt1","lpt2","lpt3","lpt4","lpt5","lpt6","lpt7","lpt8","lpt9"};if(!regex_match(n,regex("[A-Za-z][A-Za-z0-9_]{0,63}"))||reserved.count(lower(n)))fail("Invalid or reserved package: "+n);}
void vercheck(string v){if(!regex_match(v,regex("(0|[1-9][0-9]{0,5})\\.(0|[1-9][0-9]{0,5})\\.(0|[1-9][0-9]{0,5})")))fail("Invalid version: "+v);}
string read(fs::path p){ifstream f(p,ios::binary);if(!f)fail("Cannot read "+lpm_paths::utf8(p));string s;array<char,8192>b;while(f){f.read(b.data(),b.size());s.append(b.data(),size_t(f.gcount()));if(s.size()>limit)fail("File too large");}if(f.bad())fail("Read failed");return s;}
void write(fs::path p,string s){ofstream f(p,ios::binary|ios::trunc);f.write(s.data(),s.size());f.close();if(!f)fail("Write failed");}
ptree json(string s){istringstream i(s);ptree t;boost::property_tree::read_json(i,t);return t;}
string jsonout(ptree t){ostringstream o;boost::property_tree::write_json(o,t);return o.str();}
const ptree& field(const ptree&t,string k){for(auto&x:t)if(x.first==k)return x.second;fail("Missing field: "+k);}
string scalar(const ptree&t,string k){auto&v=field(t,k);if(!v.empty())fail("Invalid field: "+k);return v.data();}
void unique(const ptree&t){set<string>k;for(auto&e:t)if(e.first.empty()||!k.insert(e.first).second)fail("Invalid or duplicate JSON key");}
#include "native_integrity.hpp"
using native_integrity::hash256;
#ifdef _WIN32
struct Http{HINTERNET h;explicit Http(HINTERNET v):h(v){if(!v)fail("WinHTTP failed");}~Http(){WinHttpCloseHandle(h);}Http(const Http&)=delete;};
string download(string url){wstring w(url.begin(),url.end());URL_COMPONENTS u{};u.dwStructSize=sizeof(u);u.dwHostNameLength=DWORD(-1);u.dwUrlPathLength=DWORD(-1);if(!WinHttpCrackUrl(w.c_str(),DWORD(w.size()),0,&u)||u.nScheme!=INTERNET_SCHEME_HTTPS)fail("HTTPS required");wstring host(u.lpszHostName,u.dwHostNameLength),path(u.lpszUrlPath,u.dwUrlPathLength);Http session(WinHttpOpen(L"Lumino-LPM/0.3.1",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0));WinHttpSetTimeouts(session.h,10000,10000,10000,10000);Http conn(WinHttpConnect(session.h,host.c_str(),u.nPort,0));Http req(WinHttpOpenRequest(conn.h,L"GET",path.c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE));DWORD policy=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;if(!WinHttpSetOption(req.h,WINHTTP_OPTION_REDIRECT_POLICY,&policy,sizeof(policy)))fail("Cannot disable redirects");if(!WinHttpSendRequest(req.h,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0)||!WinHttpReceiveResponse(req.h,nullptr))fail("HTTPS request failed");DWORD status=0,size=sizeof(status);if(!WinHttpQueryHeaders(req.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&status,&size,WINHTTP_NO_HEADER_INDEX)||status!=200)fail("HTTP "+to_string(status));string s;array<char,8192>b;for(;;){DWORD n=0;if(!WinHttpReadData(req.h,b.data(),DWORD(b.size()),&n))fail("Read failed");if(!n)break;if(s.size()+n>limit)fail("Download too large");s.append(b.data(),n);}return s;}
#else
size_t receive(char*p,size_t a,size_t b,void*d){auto&s=*static_cast<string*>(d);if(a&&b>limit/a)return 0;size_t n=a*b;if(n>limit-s.size())return 0;try{s.append(p,n);}catch(...){return 0;}return n;}
string download(string url){CURL*c=curl_easy_init();if(!c)fail("curl initialization failed");string s;curl_easy_setopt(c,CURLOPT_URL,url.c_str());curl_easy_setopt(c,CURLOPT_PROTOCOLS_STR,"https");curl_easy_setopt(c,CURLOPT_FOLLOWLOCATION,0L);curl_easy_setopt(c,CURLOPT_CONNECTTIMEOUT,10L);curl_easy_setopt(c,CURLOPT_TIMEOUT,30L);curl_easy_setopt(c,CURLOPT_USERAGENT,"Lumino-LPM/0.3.1");curl_easy_setopt(c,CURLOPT_WRITEFUNCTION,receive);curl_easy_setopt(c,CURLOPT_WRITEDATA,&s);auto code=curl_easy_perform(c);long status=0;curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&status);curl_easy_cleanup(c);if(code!=CURLE_OK||status!=200)fail("Registry request failed: HTTP "+to_string(status)+" "+curl_easy_strerror(code));return s;}
#endif
string fetch(string rel){string r=lpm_env("LPM_REGISTRY");if(r.empty())r=remote;if(r.rfind("https://",0)==0){while(r.back()=='/')r.pop_back();return download(r+"/"+rel);}if(r.find("://")!=string::npos)fail("Use HTTPS or a local registry directory");return read(lpm_paths::from_utf8(r)/lpm_paths::from_utf8(rel));}
const string alphabet="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
string b64encode(const string& s){string out;for(size_t i=0;i<s.size();i+=3){unsigned a=(unsigned char)s[i],b=i+1<s.size()?(unsigned char)s[i+1]:0,c=i+2<s.size()?(unsigned char)s[i+2]:0;out+=alphabet[a>>2];out+=alphabet[((a&3)<<4)|(b>>4)];out+=i+1<s.size()?alphabet[((b&15)<<2)|(c>>6)]:'=';out+=i+2<s.size()?alphabet[c&63]:'=';}return out;}
string b64decode(const string& s){if(s.empty()||s.size()%4||s.size()>limit)fail("Invalid base64 payload");string out;auto v=[](char c){auto n=alphabet.find(c);if(n==string::npos)fail("Invalid base64 payload");return unsigned(n);};for(size_t i=0;i<s.size();i+=4){auto a=v(s[i]),b=v(s[i+1]);bool p=s[i+2]=='=',q=s[i+3]=='=';if((p&&!q)||((p||q)&&i+4!=s.size()))fail("Invalid base64 padding");unsigned c=p?0:v(s[i+2]),d=q?0:v(s[i+3]);out+=char((a<<2)|(b>>4));if(!p)out+=char((b<<4)|(c>>2));if(!q)out+=char((c<<6)|d);if((p&&(b&15))||(q&&!p&&(c&3)))fail("Invalid base64 padding bits");}return out;}
string native_filename(string n){return n+(native_platform().rfind("windows-",0)==0?".dll":".so");}
struct Package{string name,version,source,raw;map<string,string>deps;bool is_native=false;string binary;};
Package parse(string raw,bool compatibility=true){auto t=json(raw);unique(t);auto format=scalar(t,"format");Package p;p.name=scalar(t,"name");p.version=scalar(t,"version");p.raw=move(raw);namecheck(p.name);vercheck(p.version);if(compatibility&&t.get_child_optional("runtime_range")&&!lpr::matches(scalar(t,"runtime_range"),lpr::version(runtime_version())))fail("Incompatible package runtime range");
if(format=="lmpkg-1"){if(scalar(t,"lumino")!=engine)fail("Incompatible source package engine");p.source=scalar(t,"source");if(p.source.empty()||p.source.find('\0')!=string::npos)fail("Invalid source");}
else if(format=="lmpkg-2"){p.is_native=true;if(scalar(t,"type")!="native"||scalar(t,"lumino")!="2.3-dev3"||scalar(t,"platform")!=native_platform()||(compatibility&&scalar(t,"abi")!=native_abi())||scalar(t,"entry")!=native_filename(p.name))fail("Incompatible native platform, engine or ABI");p.binary=b64decode(scalar(t,"binary"));if(hash256(p.binary)!=scalar(t,"binary_sha256"))fail("Native binary SHA-256 mismatch");}
else fail("Incompatible package format");
if(auto d=t.get_child_optional("dependencies")){unique(*d);if(!d->data().empty())fail("Invalid dependencies");for(auto&e:*d){namecheck(e.first);if(!e.second.empty())fail("Invalid dependency");vercheck(e.second.data());p.deps.emplace(e.first,e.second.data());}}return p;}
fs::path store(){
    auto home=lpm_env("LUMINO_HOME");
    if(!home.empty())return fs::absolute(lpm_paths::from_utf8(home))/"packages"/"ext";
    if(!lpm_paths::installation_root().empty()&&fs::is_directory(lpm_paths::installation_root()/"packages"/"int"))return lpm_paths::installation_root()/"packages"/"ext";
#ifdef _WIN32
    auto appdata=lpm_env("LOCALAPPDATA");if(!appdata.empty())return lpm_paths::from_utf8(appdata)/"Lumino"/"packages"/"ext";
    fail("Set LUMINO_HOME");
#else
    return lpm_paths::external();
#endif
}
fs::path dir(string n){namecheck(n);return store()/n;}
bool present(string n){return fs::exists(dir(n));}
Package installed(string n,bool compatibility=false){auto d=dir(n);auto p=parse(read(d/"package.lmpkg"),compatibility);if(p.name!=n||read(d/"sha256")!=hash256(p.raw)+"\n"||(p.is_native?(p.binary!=read(d/native_filename(n))||read(d/"native.sha256")!=hash256(p.binary)+"\n"):p.source!=read(d/(n+".lmno"))))fail("Installed package damaged: "+n);return p;}
vector<string> names(){vector<string>a;if(fs::is_directory(store()))for(auto&e:fs::directory_iterator(store()))if(e.is_directory()&&lpm_paths::utf8(e.path().filename()).front()!='.')a.push_back(lpm_paths::utf8(e.path().filename()));sort(a.begin(),a.end());return a;}
void commit(Package p){fs::create_directories(store());for(auto&n:names())if(lower(n)==lower(p.name)&&n!=p.name)fail("Case collision");auto dst=dir(p.name);if(fs::is_symlink(dst))fail("Symlink package directory");auto stage=store()/(".stage-"+to_string(random_device{}())+"-"+to_string(random_device{}()));if(!fs::create_directory(stage))fail("Staging failed");auto backup=stage/"backup",ready=stage/"ready";try{fs::create_directory(ready);if(p.is_native){cout<<"Native module: runs with your user permissions. Install only trusted packages.\n";write(ready/native_filename(p.name),p.binary);write(ready/"native.sha256",hash256(p.binary)+"\n");}else write(ready/(p.name+".lmno"),p.source);write(ready/"package.lmpkg",p.raw);write(ready/"sha256",hash256(p.raw)+"\n");if(fs::exists(dst))fs::rename(dst,backup);try{fs::rename(ready,dst);}catch(...){if(fs::exists(backup))fs::rename(backup,dst);throw;}fs::remove_all(stage);}catch(...){if(!fs::exists(backup))fs::remove_all(stage);throw;}cout<<"Installed "<<p.name<<" "<<p.version<<"\n";}
struct Resolver {
    ptree idx;
    map<string,string> selected;
    set<string> active;
    vector<Package> plan;
    map<string,vector<lpr::Variant>> manifests;
    Resolver(){auto t=json(fetch("registry.json"));unique(t);if(scalar(t,"format")!="lpr-1")fail("Invalid registry format");idx=field(t,"packages");unique(idx);}
    const ptree& info(string n){namecheck(n);return field(idx,n);}
    string latest(string n){auto v=scalar(info(n),"latest");vercheck(v);return v;}
    bool routed(string n){return bool(info(n).get_child_optional("version_manifest_sha256"));}
    const vector<lpr::Variant>& variants(string n) {
        auto existing=manifests.find(n);
        if(existing!=manifests.end())return existing->second;
        auto raw=fetch("packages/"+n+"/version.json");
        if(hash256(raw)!=scalar(info(n),"version_manifest_sha256"))fail("Version manifest SHA-256 mismatch: "+n);
        auto t=json(raw);unique(t);
        if(scalar(t,"format")!="lpr-versions-1"||scalar(t,"name")!=n)fail("Invalid version manifest: "+n);
        const auto& entries=field(t,"versions");
        if(!entries.data().empty()||entries.empty()||entries.size()>1024)fail("Invalid version entries: "+n);
        vector<lpr::Variant> result;
        for(const auto& item:entries){
            if(!item.first.empty())fail("Expected versions array");
            const auto& e=item.second;unique(e);
            lpr::Variant v{scalar(e,"version"),scalar(e,"lumino"),scalar(e,"file"),scalar(e,"sha256"),"",""};
            if(e.get_child_optional("platform"))v.platform=scalar(e,"platform");
            if(e.get_child_optional("abi"))v.abi=scalar(e,"abi");
            lpr::validate(v);result.push_back(v);
        }
        return manifests.emplace(n,move(result)).first->second;
    }
    void versions(string n){
        if(!routed(n)){for(auto& x:field(info(n),"versions"))cout<<x.first<<" (legacy, compatibility unknown)\n";return;}
        for(const auto& v:variants(n))cout<<v.version<<" | "<<v.lumino<<" | "<<v.file<<" | "<<(lpr::compatible(v,lpr::version(runtime_version()),native_platform(),native_abi())?"compatible":"incompatible")<<"\n";
    }
    void resolve(string n,string v="") {
        namecheck(n);
        string filename,expected;optional<lpr::Variant> chosen;
        if(routed(n)){
            chosen=lpr::select(variants(n),v,lpr::version(runtime_version()),native_platform(),native_abi());
            if(!chosen)fail("No compatible package: "+n+(v.empty()?"":"@"+v)+" for Lumino "+runtime_version());
            v=chosen->version;filename=chosen->file;expected=chosen->sha256;
        }else{
            if(v.empty())v=latest(n);
            vercheck(v);
            auto entry=field(field(info(n),"versions"),v);filename=v;
            if(auto platform=entry.get_child_optional("platforms")){ptree copy=field(*platform,native_platform());entry=move(copy);filename+="-"+native_platform();}
            filename+=".lmpkg";expected=scalar(entry,"sha256");
        }
        if(active.count(n))fail("Dependency cycle: "+n);
        if(selected.count(n)){if(selected[n]!=v)fail("Dependency conflict: "+n);return;}
        if(selected.size()>=128)fail("Too many dependencies");
        selected[n]=v;active.insert(n);
        auto raw=fetch("packages/"+n+"/"+filename);
        if(hash256(raw)!=expected)fail("SHA-256 mismatch: "+n);
        auto p=parse(raw);
        if(p.name!=n||p.version!=v)fail("Package identity mismatch");
        if(chosen&&p.is_native!=!chosen->platform.empty())fail("Package variant type mismatch");
        for(auto& d:p.deps)resolve(d.first,d.second);
        plan.push_back(p);active.erase(n);
        if(chosen)cout<<"[LPR] "<<n<<"@"<<v<<" -> "<<filename<<" (Lumino "<<runtime_version()<<")\n";
    }
};
void apply(const vector<Package>&plan){map<string,Package> all;for(auto&n:names())all.emplace(n,installed(n));for(auto&p:plan)all.insert_or_assign(p.name,p);set<string> folded;for(auto&i:all){if(!folded.insert(lower(i.first)).second)fail("Case collision");for(auto&d:i.second.deps)if(!all.count(d.first)||all.at(d.first).version!=d.second)fail("Dependency conflict: "+i.first+" requires "+d.first+"@"+d.second);}for(auto&p:plan)commit(p);}
void verify(string n){auto p=installed(n,true);for(auto&d:p.deps)if(!present(d.first)||installed(d.first).version!=d.second)fail("Dependency mismatch: "+n);cout<<n<<" "<<p.version<<" OK\n";}
int main(int argc,char**argv){
#ifdef _WIN32
 wchar_t path[32768];auto n=GetModuleFileNameW(nullptr,path,32768);if(n>0&&n<32768)lpm_paths::installation_root()=fs::path(wstring(path,n)).parent_path();
#elif defined(__linux__)
 error_code ec;auto p=fs::read_symlink("/proc/self/exe",ec);if(!ec)lpm_paths::installation_root()=p.parent_path();
#endif
try{auto a=lpm_args(argc,argv);if(a.empty()||a[0]=="help"||a[0]=="--help"){cout<<"LPM 0.3.1 independent version-aware\ninstall NAME[@VERSION] | install FILE.lmpkg | uninstall NAME | update NAME|--all | search [NAME] | info NAME | versions NAME | --runtime-version | list [--int|--ext] | verify [NAME] | init NAME | build | --version\n";return 0;}auto c=a[0];if(c=="--runtime-version"){cout<<runtime_version()<<"\n";return 0;}if(c=="versions"&&a.size()==2){runtime_version();Resolver r;r.versions(a[1]);return 0;}if(c=="--version"){cout<<"LPM 0.3.1 (C++23)\n";return 0;}if(c=="--native-abi"){cout<<native_abi()<<"\n";return 0;}if(c=="list"&&(a.size()==1||(a.size()==2&&(a[1]=="--int"||a[1]=="--ext")))){if(a.size()==2&&a[1]=="--int"){for(string n:{"Console","pkgExtension","multitasks"})cout<<n<<" "<<runtime_version()<<" (internal)\n";if(lpr::matches(">=2.6.2 <2.7.0",lpr::version(runtime_version())))cout<<"systcm "<<runtime_version()<<" (internal)\n";for(string n:{"math","random","time","filemgr","OS","smanip","rescon"})cout<<n<<" 2.4-dev1 (internal)\n";}else for(auto&n:names())cout<<n<<" "<<installed(n).version<<"\n";return 0;}if(c=="verify"&&a.size()<=2){if(a.size()==2)verify(a[1]);else for(auto&n:names())verify(n);return 0;}if(c=="uninstall"&&a.size()==2){auto n=a[1];if(!present(n))fail("Not installed");for(auto&o:names())if(o!=n&&installed(o).deps.count(n))fail("Required by "+o);fs::remove_all(dir(n));cout<<"Uninstalled "<<n<<"\n";return 0;}if(c=="init"&&a.size()==2){namecheck(a[1]);auto d=lpm_paths::from_utf8(a[1]);if(!fs::create_directory(d))fail("Project exists");ptree t;t.put("format","lmpkg-1");t.put("name",a[1]);t.put("version","0.1.0");t.put("lumino",engine);t.put("runtime_range",">=2.6.0 <2.7.0");write(d/"package.json",jsonout(t));write(d/(a[1]+".lmno"),"addm //Console//\nConsole.init()\nfunction hello(; return:(VOID)):{Console.println(\"Hello!\")}\n");return 0;}if(c=="build"&&a.size()==1){auto t=json(read("package.json"));unique(t);auto n=scalar(t,"name");namecheck(n);if(scalar(t,"format")=="lmpkg-2"){auto binary=read(native_filename(n));t.put("type","native");t.put("lumino","2.3-dev3");t.put("platform",native_platform());t.put("abi",native_abi());t.put("entry",native_filename(n));t.put("binary_sha256",hash256(binary));t.put("binary",b64encode(binary));}else t.put("source",read(n+".lmno"));auto p=parse(jsonout(t));if(p.raw.size()>limit)fail("Package too large");auto f=p.name+"-"+p.version+(p.is_native?"-"+native_platform():"")+".lmpkg";if(fs::exists(f))fail("Output exists");write(f,p.raw);cout<<f<<"\nSHA-256: "<<hash256(p.raw)<<"\n";return 0;}if(c=="install"&&a.size()==2){runtime_version();if(lpm_paths::from_utf8(a[1]).extension()==".lmpkg"){cout<<"Local package: no remote authenticity check\n";apply({parse(read(lpm_paths::from_utf8(a[1])))});return 0;}Resolver r;auto pos=a[1].find('@');r.resolve(a[1].substr(0,pos),pos==string::npos?"":a[1].substr(pos+1));apply(r.plan);return 0;}if(c=="update"&&a.size()==2){runtime_version();Resolver r;auto ns=a[1]=="--all"?names():vector<string>{a[1]};for(auto&n:ns){if(!present(n))fail("Not installed");r.resolve(n);}apply(r.plan);return 0;}if(c=="search"&&a.size()<=2){Resolver r;for(auto&i:r.idx)if(a.size()==1||lower(i.first).find(lower(a[1]))!=string::npos)cout<<i.first<<" "<<r.latest(i.first)<<" "<<i.second.get<string>("description","")<<"\n";return 0;}if(c=="info"&&a.size()==2){Resolver r;cout<<jsonout(r.info(a[1]));return 0;}fail("Unknown command or invalid arguments");}catch(const exception&e){cerr<<"LPMError: "<<e.what()<<"\n";return 1;}}
