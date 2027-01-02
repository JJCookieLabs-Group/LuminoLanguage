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
    out->functions["touch_scalars"]=native([](A args){
        if(args.size()!=2||args[0]->type_id!=LVSId::List||args[1]->type_id!=LVSId::List)throw Error("expected two lists");
        auto& f=args[0]->a();auto& b=args[1]->a();if(f.empty()||b.empty())throw Error("empty lists");
        f[0]->d()=9.5;b[0]->b()=false;return integer_small(f.size()+b.size());
    });
    return out.release();
}
LUMINO_EXPORT void lumino_native_close(NativeModule* module){delete module;}
