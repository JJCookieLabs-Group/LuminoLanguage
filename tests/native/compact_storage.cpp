#include "native_values.hpp"
void require(bool ok){if(!ok)throw Error("compact CLVS storage regression");}
int main(){
    auto d=val("dct");auto p=clvs_packed_dict(d);require(p&&p->packed);
    for(int64_t i=0;i<1000;++i)p->put(i,2*i);
    require(p->dense_mode&&p->locate(100)==100&&clvs_collection_size(d)==1000);
    p->put(-5,99);require(!p->dense_mode&&indexv(d,integer(100))->i()==200);
    require(indexv(d,integer(-5))->i()==99);
    dictput(d,num(100.0),integer(42));require(!p->packed&&indexv(d,integer(100))->i()==42&&clvs_collection_size(d)==1001);
    auto s=val("set");auto q=clvs_packed_set(s);require(q&&q->packed);for(int i=0;i<20;++i){clvs_set_add_small(s,i);clvs_set_add_small(s,i);}
    require(clvs_collection_size(s)==20&&contains(s,integer(12))&&!contains(s,integer(50)));
    auto& a=s->a();require(!q->packed&&a.size()==20);a.push_back(integer(100));require(contains(s,integer(100)));
    auto l=clvs_runtime_sequence({integer(1),integer(2)},"lst");auto lp=clvs_native_list(l);require(lp&&lp->packed&&lp->native_values.size()==2);require(indexv(l,integer(1))->i()==2&&lp->packed);
    auto typed=check(l,"lst:int");auto tp=clvs_native_list(typed);require(tp&&tp->packed);require(check(typed,"lst:int")==typed);
    typed->a().push_back(integer(3));require(!tp->packed&&check(typed,"lst:int")==typed&&clvs_collection_size(typed)==3);
    auto t=check(clvs_runtime_sequence({integer(4),integer(5)},"tuple"),"tuple:int");auto pt=clvs_native_tuple(t);require(pt&&pt->packed&&pt->native_length==2);require(indexv(t,integer(-1))->i()==5&&pt->packed);
    auto view=clvs_sequence(t);require(!pt->packed&&view.size()==2&&view[0]->i()==4);require(check(t,"tuple:int")==t);
    // Native SDK exposure still materializes the canonical legacy storage.
    auto native=val("dct");dictput(native,integer(1),integer(2));clvs_external_native=true;
    auto& raw=native->dict();raw[0].second=integer(7);require(indexv(native,integer(1))->i()==7);
    return 0;
}
