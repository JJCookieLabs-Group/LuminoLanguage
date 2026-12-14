#include "native_values.hpp"
void require(bool ok){if(!ok)throw Error("fixed tuple storage regression");}
int main(){
    auto t=arr({integer(1),text("a")},"tuple");
    auto p=dynamic_cast<LVSFixedTuple*>(t.get());
    require(p && !p->legacy && p->length==2 && p->data && p->a_.empty());
    require(indexv(t,integer(-1))->s()=="a");
    require(contains(t,integer(1)) && equal(t,t->clone()));
    require(show(t)=="(1, a)" && iterable(t).size()==2 && tupleargs(t).size()==2);
    require(!p->legacy && p->a_.empty());
    auto typed=check(arr({integer(7),integer(cpp_int(1)<<100)},"tuple"),"tuple:int");
    auto q=dynamic_cast<LVSFixedTypedTuple*>(typed.get());
    require(q && q->data && q->length==2 && !q->legacy && q->a_.empty());
    require(indexv(typed,integer(1))->i()==(cpp_int(1)<<100));
    require(check(typed,"tuple:int")==typed && !q->legacy);
    auto clone=typed->clone();
    require(dynamic_cast<LVSFixedTypedTuple*>(clone.get()) && equal(clone,typed));
    // Legacy native SDK virtual vector access transitions exactly once.
    A& legacy=t->a();
    require(p->legacy && !p->data && legacy.size()==2);
    legacy.push_back(integer(9));
    require(indexv(t,integer(2))->i()==9 && &legacy==&t->a());
    require(clvs_sequence(t).size()==3);
    auto empty=arr({},"tuple");
    require(clvs_sequence(empty).empty() && tupleargs(empty).empty());
    require(!dynamic_cast<LVSFixedTuple*>(empty.get())->legacy);
    return 0;
}
