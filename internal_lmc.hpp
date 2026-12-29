#pragma once
// Internal packages are LMC2 link programs. Their exported C++ primitives
// retain their original identities and calling conventions (including special
// Console operations, typed math kernels and scoped codeExtension methods).
// Ordinary user bytecode cannot resolve the reserved _native_ namespace.
namespace internal_lmc {
inline constexpr std::array<string_view,12> packages={
    "Console","codeExtension","math","random","time","filemgr","OS","systcm",
    "smanip","rescon","multitasks","lumlan"
};
inline constexpr const char* marker=".lmc-layout";
inline string canonical(string n){return n=="pkgExtension"?"codeExtension":n;}
inline bool public_name(string_view n){return !n.empty()&&n.front()!='_';}
inline vector<string> exports(const S& native_scope){
    vector<string> names;
    for(const auto& [n,b]:native_scope->data)if(public_name(n))names.push_back(n);
    return names;
}
inline fs::path file(const fs::path& directory,const string& name){
    return directory/name/(name+".lmc");
}
inline lvm::P program(const string& name,const S& primitives){
    auto code=lvm::program();
    auto names=exports(primitives);
    if(names.empty())lvm::emit(code,lvm::Op::Nop).line=1;
    else{
        auto& i=lvm::emit(code,lvm::Op::LoadMembers,"_native_"+name);
        i.names=names;i.sources=names;i.line=1;
    }
    return code;
}
inline S link(const fs::path& base,string name,const S& primitives){
    if(base.empty())return primitives; // e.g. a freestanding worker shell
    name=canonical(std::move(name));
    const auto directory=base/"packages"/"int";
    const auto path=file(directory,name);
    if(!fs::exists(path)){
        if(fs::exists(directory/marker))throw Error("missing internal LMC package: "+name);
        return primitives; // old/standalone runtime support, without LMC layout marker
    }
    // Linking accepts either syntax-mode header only here, because the
    // restricted import-only instructions do not interpret source syntax.
    auto code=lmc::load(path,nullptr,false,true);
    auto expected=exports(primitives);
    if(code->ins.size()!=1)throw Error("invalid internal LMC link program: "+name);
    const auto& i=code->ins.front();
    if(expected.empty()){
        if(i.op!=lvm::Op::Nop)throw Error("invalid empty internal LMC package: "+name);
        return primitives;
    }
    if(i.op!=lvm::Op::LoadMembers||i.t!="_native_"+name||i.names!=expected||i.sources!=expected)
        throw Error("internal LMC exports do not match engine: "+name);
    // Link the public table described by bytecode against the native table.
    // Preserve hidden bookkeeping, especially scoped codeExtension exports.
    auto linked=scope(primitives->parent());
    for(const auto& [key,b]:primitives->data)if(!public_name(key))linked->data.emplace(key,b);
    for(size_t j=0;j<i.names.size();++j)
        linked->data.emplace(i.names[j],primitives->data.at(i.sources[j]));
    return linked;
}
inline void write_package(const fs::path& output,const string& name,const S& primitives){
    auto path=file(output,name);fs::create_directories(path.parent_path());
    const auto bytes=lmc::encode(program(name,primitives));
    if(fs::exists(path)){
        if(fs::file_size(path)!=bytes.size())throw Error("stale internal LMC: "+name+" (regenerate into a clean directory)");
        std::ifstream in(path,std::ios::binary);
        string previous(bytes.size(),'\0');
        if(!in.read(previous.data(),std::streamsize(previous.size()))||previous!=bytes)
            throw Error("stale internal LMC: "+name+" (regenerate into a clean directory)");
    }else lmc::save(path,program(name,primitives));
}
inline void finish(const fs::path& output){
    std::ofstream out(output/marker,std::ios::binary|std::ios::trunc);
    out<<"lumino-internal-lmc2-1\n";out.close();
    if(!out)throw Error("cannot write internal LMC layout marker");
}
}
