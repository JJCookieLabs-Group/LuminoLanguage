#pragma once
namespace adaptive_lazy {
inline bool caching=false;
// Length-prefix each AST field; identical text in a different lexical form
// cannot collide through ambiguous concatenation. Location is retained for
// error/debug line fidelity. Dependencies are resolved dynamically at runtime.
inline void fingerprint(const N& n,string& out,unsigned depth=0){
    if(depth>512||out.size()>lmc::max_size)throw Error("lazy-run: function cache fingerprint limit");
    if(!n){out+="N";return;}out+="Y";
    auto field=[&](string_view s){out+=to_string(s.size());out+=':';out.append(s);};
    field(n->kind_);field(n->t);field(n->u);field(to_string(n->line));
    field(to_string(n->names.size()));for(const auto& name:n->names)field(name);
    field(to_string(n->children_.size()));for(const auto& child:n->children_)fingerprint(child,out,depth+1);
}
inline void materialize(const shared_ptr<lvm::Function>& fn){
    if(!fn||!fn->deferred)return;
    const auto node=fn->deferred;const bool lambda=node->k()=="lambda";
    auto* profile=adaptive_profile::current.load(memory_order_acquire);
    const auto materialize_start=chrono::steady_clock::now();
    auto compile=[&](){
        adaptive_counts::add(adaptive_counts::compiled_functions);
        const auto start=chrono::steady_clock::now();lvm::Compiler compiler;auto p=compiler.program();
        auto& i=lvm::emit(p,lambda?lvm::Op::Closure:lvm::Op::Define,lambda?"":node->t);
        i.fn=lambda?compiler.lambda_def(node,true):compiler.function_def(node,true);
        i.line=node->line;
        if(lambda)lvm::emit(p,lvm::Op::Pop);
        if(profile)profile->lazy_compile_ns.fetch_add(chrono::duration_cast<chrono::nanoseconds>(chrono::steady_clock::now()-start).count(),memory_order_relaxed);return p;
    };
    lvm::P program;
    if(caching){
        string key="lazy-function-ast-v1\n";bool key_valid=true;
        try{fingerprint(node,key);}catch(const exception&){key_valid=false;}
        if(key_valid){auto result=adaptive_cache::get(key,compile);program=std::move(result.program);adaptive_counts::add(result.hit?adaptive_counts::lazy_cache_hits:adaptive_counts::lazy_cache_misses);}
        else{program=compile();adaptive_counts::add(adaptive_counts::lazy_cache_misses);}
    }else program=compile();
    if(!program||program->ins.empty()||!program->ins.front().fn)throw Error("lazy-run: invalid materialized function");
    auto ready=program->ins.front().fn;
    if(ready->deferred||!ready->body||ready->name!=fn->name||ready->module!=fn->module)throw Error("lazy-run: mismatched function cache");
    // Preserve descriptor identity used by existing closures and optimizer
    // guards. No runtime bindings, scopes or mutable results are cached.
    *fn=std::move(*ready);adaptive_counts::add(adaptive_counts::materialized_functions);
    if(profile)profile->lazy_materialize_ns.fetch_add(chrono::duration_cast<chrono::nanoseconds>(chrono::steady_clock::now()-materialize_start).count(),memory_order_relaxed);
}
}
