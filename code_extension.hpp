#pragma once
// Immutable process context, populated before any Runtime or worker starts.
namespace code_extension {
inline constexpr const char* runtime_version="2.6.5";
struct Context {
    vector<string> args;
    unordered_set<string_view> indexed_args;
    string entry, executable, mode="interactive";
};
inline Context process;
inline bool name(const string& s){return s=="codeExtension"||s=="pkgExtension";}
inline void set(const vector<string>& a,size_t first,string entry,string mode){
    process.indexed_args.clear();
    process.args.assign(a.begin()+first,a.end());
    if(process.args.size()>=32){
        process.indexed_args.reserve(process.args.size());
        for(const auto& arg:process.args)process.indexed_args.emplace(arg);
    }
    process.entry=std::move(entry);process.mode=std::move(mode);
}
enum class Op:uint8_t{Args,Argc,Arg,HasArg,Entry,Executable,Cwd,Mode,Version,IsCompiled,Other};
inline constexpr std::array<std::pair<string_view,Op>,10> members{{
    {"args",Op::Args},{"argc",Op::Argc},{"arg",Op::Arg},{"hasArg",Op::HasArg},
    {"entry",Op::Entry},{"executable",Op::Executable},{"cwd",Op::Cwd},{"mode",Op::Mode},
    {"version",Op::Version},{"isCompiled",Op::IsCompiled}
}};
inline Op lookup(string_view n){for(auto [key,op]:members)if(n==key)return op;return Op::Other;}
inline size_t arity(Op op){return op==Op::Arg||op==Op::HasArg?1:0;}
inline V invoke(Op op,std::span<const V> a){
    if(a.size()!=arity(op))throw Error("codeExtension: incorrect number of arguments");
    switch(op){
    case Op::Args:{A out;out.reserve(process.args.size());for(auto& x:process.args)out.push_back(text(x));return arr(std::move(out));}
    case Op::Argc:return integer(process.args.size());
    case Op::Arg:{auto i=small(a[0]);if(i<0||uint64_t(i)>=process.args.size())throw Error("codeExtension: argument index out of range");return text(process.args[size_t(i)]);}
    case Op::HasArg:{const auto key=stringval(a[0]);return make_lumino_bool(process.indexed_args.empty()?find(process.args.begin(),process.args.end(),key)!=process.args.end():process.indexed_args.contains(key));}
    case Op::Entry:return text(process.entry);
    case Op::Executable:return text(process.executable);
    case Op::Cwd:return text(lpm_paths::utf8(fs::current_path()));
    case Op::Mode:return text(process.mode);
    case Op::Version:return text(runtime_version);
    case Op::IsCompiled:return make_lumino_bool(process.mode=="bytecode"||process.mode=="native");
    default:throw Error("unknown codeExtension operation");
    }
}
inline void bind(const S& s){
    for(auto [n,op]:members)declare(s,string(n),"any",native([op](A a){return invoke(op,std::span<const V>(a.data(),a.size()));}),true);
}
}
