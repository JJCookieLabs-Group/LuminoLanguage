#include "native_module.hpp"

LUMINO_EXPORT const char* lumino_native_abi(){return native_abi();}
LUMINO_EXPORT const char* lumino_native_name(){return "nativecli";}
LUMINO_EXPORT NativeModule* lumino_native_open(const NativeHost*){
    auto out=make_unique<NativeModule>();
    out->functions["main"]=native([](A args){
        if(args.size()!=1||args[0]->k()!="lst")throw Error("expected list");
        for(auto& arg:args[0]->a())cout<<"["<<stringval(arg)<<"]\n";
        return integer_small(args[0]->a().size());
    });
    return out.release();
}
LUMINO_EXPORT void lumino_native_close(NativeModule* module){delete module;}
