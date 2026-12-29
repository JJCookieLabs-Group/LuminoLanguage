#pragma once
// Immutable process context, populated before any Runtime or worker starts.
namespace code_extension {
inline constexpr const char* runtime_version="2.6.3-dev2";
struct Context {
    vector<string> args;
    string entry, executable, mode="interactive";
};
inline Context process;
inline bool name(const string& s){return s=="codeExtension"||s=="pkgExtension";}
inline void set(const vector<string>& a,size_t first,string entry,string mode){
    process.args.assign(a.begin()+first,a.end());
    process.entry=std::move(entry);process.mode=std::move(mode);
}
inline void arity(const A& a,size_t n){if(a.size()!=n)throw Error("codeExtension: incorrect number of arguments");}
inline void bind(const S& s){
    auto add=[&](const string& n,V f){declare(s,n,"any",std::move(f),true);};
    add("args",native([](A a){arity(a,0);A out;out.reserve(process.args.size());for(auto& x:process.args)out.push_back(text(x));return arr(std::move(out));}));
    add("argc",native([](A a){arity(a,0);return integer(process.args.size());}));
    add("arg",native([](A a){arity(a,1);auto i=small(a[0]);if(i<0||uint64_t(i)>=process.args.size())throw Error("codeExtension: argument index out of range");return text(process.args[size_t(i)]);}));
    add("hasArg",native([](A a){arity(a,1);auto key=stringval(a[0]);return make_lumino_bool(find(process.args.begin(),process.args.end(),key)!=process.args.end());}));
    add("entry",native([](A a){arity(a,0);return text(process.entry);}));
    add("executable",native([](A a){arity(a,0);return text(process.executable);}));
    add("cwd",native([](A a){arity(a,0);return text(lpm_paths::utf8(fs::current_path()));}));
    add("mode",native([](A a){arity(a,0);return text(process.mode);}));
    add("version",native([](A a){arity(a,0);return text(runtime_version);}));
    add("isCompiled",native([](A a){arity(a,0);return make_lumino_bool(process.mode=="bytecode"||process.mode=="native");}));
}
}
