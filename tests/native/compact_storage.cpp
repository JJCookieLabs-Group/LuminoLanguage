#include "native_values.hpp"
void require(bool ok){if(!ok)throw Error("compact CLVS storage regression");}
int main(){
    {
    CLVSIntBuffer ar;
    for(int64_t i=0;i<100000;++i)ar.push_back(i*2);
    require(std::holds_alternative<CLVSIntBuffer::Run>(*ar.data));
    require(ar.find_index(199998)==99999&&ar.find_index(3)==CLVSIntBuffer::not_found);
    require(ar.count(10)==1&&ar.count(3)==0);
    auto ar_copy=ar;ar.reverse();
    require(ar.data!=ar_copy.data&&ar.get(0)==199998&&ar_copy.get(0)==0);
    require(std::holds_alternative<CLVSIntBuffer::Run>(*ar.data));
    require(ar.erase_at(ar.size()-1)==0&&ar.erase_at(0)==199998);
    require(std::holds_alternative<CLVSIntBuffer::Run>(*ar.data)&&ar.size()==99998);
    ar.clear();require(ar.empty()&&ar_copy.size()==100000);
    CLVSIntBuffer repeated;for(int i=0;i<100000;++i)repeated.push_back(9);
    require(repeated.count(9)==100000&&repeated.find_index(9)==0);
    require(repeated.erase_at(500)==9&&repeated.size()==99999&&std::holds_alternative<CLVSIntBuffer::Run>(*repeated.data));
    CLVSIntBuffer wide({INT64_MAX,0,INT64_MIN,INT64_MAX});auto wide_copy=wide;
    require(wide.count(INT64_MAX)==2&&wide.find_index(INT64_MIN)==2);
    wide.reverse();require(wide.get(1)==INT64_MIN&&wide_copy.get(1)==0);
    require(wide.erase_at(1)==INT64_MIN&&wide.size()==3);
    CLVSIntBuffer extreme({0,INT64_MIN});extreme.reverse();
    require(extreme.get(0)==INT64_MIN&&extreme.get(1)==0);
    }

    auto raw_bytes=packed_bytes(vector<unsigned char>(1048576,42));
    require(clvs_native_bytes(raw_bytes)&&clvs_collection_size(raw_bytes)==1048576);
    require(indexv(raw_bytes,integer(-1))->i()==42&&clvs_native_bytes(raw_bytes));
    require(contains(raw_bytes,num(42.0))&&!contains(raw_bytes,integer(256))&&clvs_native_bytes(raw_bytes));
    auto raw_copy=raw_bytes->clone();
    require(equal(raw_bytes,raw_copy)&&clvs_native_bytes(raw_copy)&&clvs_native_bytes(raw_bytes));
    auto short_raw=packed_bytes({0,255,42});
    auto legacy_bytes=short_raw->clone();
    auto& exposed_bytes=legacy_bytes->a();
    require(!clvs_native_bytes(legacy_bytes)&&exposed_bytes.size()==3);
    exposed_bytes[1]=integer(7);
    require(indexv(legacy_bytes,integer(1))->i()==7&&indexv(short_raw,integer(1))->i()==255);

    auto d=val("dct");auto p=clvs_packed_dict(d);require(p&&p->packed);
    for(int64_t i=0;i<1000;++i)p->put(i,2*i);
    require(p->data->dense_mode&&p->locate(100)==100&&clvs_collection_size(d)==1000);
    require(p->data->sequential&&p->data->dense_values.size()==1000&&p->data->order.empty()&&p->data->occupied.empty()&&p->data->positions.empty());
    auto clone=d->clone();auto cp=clvs_packed_dict(clone);require(cp&&cp->data==p->data&&cp->data->sequential&&cp->data->order.empty());
    cp->put(1003,23);require(cp->data!=p->data);cp->put(1001,13);cp->put(1000,11);
    require(!cp->data->sequential&&cp->data->dense_mode&&cp->count()==1003&&cp->locate(1003)==1000&&cp->locate(1001)==1001&&cp->locate(1000)==1002);
    require(!cp->contains_key(1002)&&!p->contains_key(1003)&&p->count()==1000);
    auto& entries=clone->dict();require(entries.size()==1003&&entries[1000].first->i()==1003&&entries[1001].first->i()==1001&&entries[1002].first->i()==1000);
    p->put(-5,99);require(!p->data->dense_mode&&indexv(d,integer(100))->i()==200);
    require(indexv(d,integer(-5))->i()==99);
    auto sparse_copy=d->clone();auto sc=clvs_packed_dict(sparse_copy);
    require(sc&&sc->data==p->data);
    int64_t number=0;require(sc->get(-5,number)&&number==99&&sc->data==p->data);
    auto ptr=sc->value_ptr(-5);require(ptr&&sc->data!=p->data);*ptr=123;
    require(indexv(d,integer(-5))->i()==99&&indexv(sparse_copy,integer(-5))->i()==123);
    auto material_copy=d->clone();auto mc=clvs_packed_dict(material_copy);
    require(mc&&mc->data==p->data);
    material_copy->dict();require(!mc->packed&&p->packed&&p->get(-5,number)&&number==99);
    dictput(d,num(100.0),integer(42));require(!p->packed&&indexv(d,integer(100))->i()==42&&clvs_collection_size(d)==1001);
    auto s=val("set");auto q=clvs_packed_set(s);require(q&&q->packed);for(int i=0;i<20;++i){clvs_set_add_small(s,i);clvs_set_add_small(s,i);}
    require(clvs_collection_size(s)==20&&contains(s,integer(12))&&!contains(s,integer(50)));
    auto set_copy=s->clone();auto sq=clvs_packed_set(set_copy);require(sq&&sq->data==q->data);sq->put(99,0);require(sq->data!=q->data&&!q->contains_key(99)&&sq->contains_key(99));
    auto& a=s->a();require(!q->packed&&a.size()==20);a.push_back(integer(100));require(contains(s,integer(100)));
    auto l=clvs_runtime_sequence({integer(1),integer(2)},"lst");auto lp=clvs_native_list(l);require(lp&&lp->packed&&lp->native_values.size()==2);require(indexv(l,integer(1))->i()==2&&lp->packed);
    auto typed=check(l,"lst:int");auto tp=clvs_native_list(typed);require(tp&&tp->packed);require(check(typed,"lst:int")==typed);
    typed->a().push_back(integer(3));require(!tp->packed&&check(typed,"lst:int")==typed&&clvs_collection_size(typed)==3);
    auto t=check(clvs_runtime_sequence({integer(4),integer(5)},"tuple"),"tuple:int");auto pt=clvs_native_tuple(t);require(pt&&pt->packed&&pt->native_length==2);require(indexv(t,integer(-1))->i()==5&&pt->packed);
    auto view=clvs_sequence(t);require(!pt->packed&&view.size()==2&&view[0]->i()==4);require(check(t,"tuple:int")==t);
    // Narrow storage, promotion and COW must preserve exact integer semantics.
    CLVSIntBuffer b;
    for(int64_t i=0;i<200000;++i)b.push_back(i^1);
    require(std::holds_alternative<CLVSIntBuffer::Narrow>(*b.data)&&b.size()==200000);
    auto snapshot=b;require(snapshot.data==b.data);
    b.set(0,INT64_MIN);require(b.data!=snapshot.data&&std::holds_alternative<CLVSIntBuffer::Wide>(*b.data));
    require(b.get(0)==INT64_MIN&&snapshot.get(0)==1&&snapshot.get(199999)==199998);
    b.push_back(INT64_MAX);require(b.contains(INT64_MAX)&&!snapshot.contains(INT64_MAX));
    CLVSIntBuffer run;
    for(int64_t i=0;i<200000;++i)run.push_back(10-i*3);
    require(std::holds_alternative<CLVSIntBuffer::Run>(*run.data)&&run.size()==200000);
    auto run_snapshot=run;require(run.contains(10)&&run.contains(7)&&!run.contains(8));
    run.sort();require(run.get(0)==10-199999*3&&run.get(199999)==10&&run_snapshot.get(0)==10);
    run.set(1,123);require(std::holds_alternative<CLVSIntBuffer::Narrow>(*run.data)&&run.get(1)==123&&run_snapshot.get(1)==7);
    CLVSIntBuffer extreme;extreme.push_back(0);extreme.push_back(INT64_MIN);
    require(extreme.contains(INT64_MIN)&&!extreme.contains(INT64_MAX));
    extreme.sort();require(extreme.get(0)==INT64_MIN&&extreme.get(1)==0);
    extreme.push_back(INT64_MAX);require(extreme.get(2)==INT64_MAX);
    CLVSIntBuffer repeat;for(int i=0;i<1000;++i)repeat.push_back(42);
    require(repeat.contains(42)&&!repeat.contains(41)&&repeat.size()==1000);
    auto narrow=clvs_runtime_sequence({integer(-5),integer(7)},"lst");
    auto np=clvs_native_list(narrow);auto copied=narrow->clone();auto cp2=clvs_native_list(copied);
    require(np&&cp2&&np->native_values.data==cp2->native_values.data);
    np->native_values.push_back(INT64_MAX);
    require(cp2->native_values.size()==2&&np->native_values.size()==3);
    // Large list operators and COW append must not materialize boxes or
    // allocate a transient full duplicate before growing.
    CLVSIntBuffer seven({7});auto repeated=seven.repeated(1000000);
    require(std::holds_alternative<CLVSIntBuffer::Run>(*repeated.data)&&repeated.size()==1000000&&repeated.get(999999)==7);
    auto joined=repeated.joined(seven);require(joined.size()==1000001&&joined.get(1000000)==7&&std::holds_alternative<CLVSIntBuffer::Run>(*joined.data));
    joined.set(0,8);require(repeated.get(0)==7&&seven.get(0)==7&&joined.get(0)==8);
    auto append_snapshot=snapshot;append_snapshot.push_back(31);auto tail_storage=append_snapshot.tail();
    require(tail_storage&&tail_storage->base==snapshot.data&&tail_storage->values.size()==1&&append_snapshot.size()==200001&&snapshot.size()==200000);
    auto tail_copy=append_snapshot;tail_copy.push_back(-77);tail_copy.set(200000,-78);
    require(append_snapshot.get(200000)==31&&tail_copy.get(200000)==-78&&tail_copy.get(200001)==-77&&tail_copy.tail()->base==snapshot.data);
    require(tail_copy.find_index(-77)==200001&&tail_copy.count(-78)==1&&tail_copy.find_index(1)==0);
    auto tail_twice=tail_copy.repeated(2);require(tail_twice.size()==400004&&tail_twice.get(200001)==-77&&tail_twice.get(200002)==1&&tail_twice.get(400003)==-77);
    auto tail_join=tail_copy.joined(append_snapshot);require(tail_join.size()==400003&&tail_join.get(200001)==-77&&tail_join.get(400002)==31);
    auto ordered=CLVSIntBuffer::from_ordered_values(4,[](auto visit){for(int64_t v:{8,11,14,17})visit(v);});
    require(std::holds_alternative<CLVSIntBuffer::Run>(*ordered.data)&&ordered.get(3)==17);
    auto ordered_narrow=CLVSIntBuffer::from_ordered_values(3,[](auto visit){for(int64_t v:{3,17,-2})visit(v);});
    require(std::holds_alternative<CLVSIntBuffer::Narrow>(*ordered_narrow.data)&&ordered_narrow.get(2)==-2);
    auto ordered_wide=CLVSIntBuffer::from_ordered_values(3,[](auto visit){for(int64_t v:{INT64_MAX,int64_t(0),INT64_MIN})visit(v);});
    require(std::holds_alternative<CLVSIntBuffer::Wide>(*ordered_wide.data)&&ordered_wide.get(0)==INT64_MAX&&ordered_wide.get(2)==INT64_MIN);

    require(tail_copy.erase_at(200000)==-78&&tail_copy.pop_back()==-77&&tail_copy.data==snapshot.data);
    auto promoted=snapshot;promoted.push_back(INT64_MAX);require(promoted.get(200000)==INT64_MAX&&snapshot.size()==200000&&promoted.tail()->base==snapshot.data);
    promoted.set(0,INT64_MIN);require(promoted.get(0)==INT64_MIN&&promoted.get(200000)==INT64_MAX&&snapshot.get(0)==1&&std::holds_alternative<CLVSIntBuffer::Wide>(*promoted.data));
    auto sorted=append_snapshot;sorted.sort();require(!sorted.tail()&&sorted.get(0)==0&&append_snapshot.get(0)==1);
    auto reversed=append_snapshot;reversed.reverse();require(!reversed.tail()&&reversed.get(0)==31&&reversed.get(200000)==1);
    auto growth=snapshot;for(int64_t i=0;i<4097;i++)growth.push_back(-i-1);require(!growth.tail()&&growth.size()==204097&&growth.get(204096)==-4097&&snapshot.size()==200000);
    while(!append_snapshot.empty())append_snapshot.pop_back();require(std::holds_alternative<CLVSIntBuffer::Run>(*append_snapshot.data)&&snapshot.size()==200000);
    // Preflight rejects an unaffordable new allocation before detaching
    // or altering the shared data (worker memory budgets remain enforced).
    {
        multitasks_impl::MemoryBudget budget;budget.limit=1024;
        auto bounded=snapshot;bool failed=false;multitasks_impl::active_memory_budget=&budget;
        try{bounded.push_back(13);}catch(const multitasks_impl::MemoryLimitExceeded&){failed=true;}
        multitasks_impl::active_memory_budget=nullptr;
        require(failed&&bounded.data==snapshot.data&&bounded.size()==200000);
    }
    {
        multitasks_impl::MemoryBudget budget;budget.limit=1024;
        bool failed=false;multitasks_impl::active_memory_budget=&budget;
        try{snapshot.joined(snapshot);}catch(const multitasks_impl::MemoryLimitExceeded&){failed=true;}
        multitasks_impl::active_memory_budget=nullptr;
        require(failed&&snapshot.size()==200000);
    }

    auto& materialized=narrow->a();require(materialized[2]->i()==INT64_MAX&&cp2->packed);
    // Immutable string storage is shared; legacy references and internal
    // appends detach, even if an old mutable reference is retained.
    auto big=text(string(1024,'x'));
    auto big1=big->clone(),big2=big1->clone();
    auto& x=static_cast<LVSString&>(*big);
    auto& x1=static_cast<LVSString&>(*big1);
    auto& x2=static_cast<LVSString&>(*big2);
    require(!x.frozen()&&x1.frozen()&&x2.frozen());
    require(x.shared_payload()==x1.shared_payload()&&x1.shared_payload()==x2.shared_payload());
    auto& held=big->s();held[0]='p';
    auto newcopy=big->clone();held[1]='q';
    require(newcopy->sread()[1]=='x'&&big->sread().substr(0,2)=="pq"&&big1->sread()[0]=='x');
    clvs_append_string(big1,"!");require(big1->sread().size()==1025&&big2->sread().size()==1024);
    big2->s()[1]='s';require(big1->sread()[1]=='x'&&big2->sread()[1]=='s');
    // Flat scalar payloads share backing but never GC Value children. Read
    // index/length/member lookup does not materialize; mutable APIs do.
    auto mixed=val("lst");auto& old_items=mixed->a();
    for(int i=0;i<64;i++){if(i%2)old_items.push_back(text("item"+to_string(i)));else old_items.push_back(integer(i));}
    auto m1=clvs_flat_snapshot(mixed),m2=clvs_flat_snapshot(mixed);
    require(m1&&m2&&clvs_frozen_flat(m1)==clvs_frozen_flat(m2));
    require(clvs_collection_size(m1)==64&&indexv(m1,integer(1))->sread()=="item1"&&clvs_frozen_flat(m1));
    // A once-exposed vector may be edited without another a() call.
    old_items[0]=integer(100);
    auto m3=clvs_flat_snapshot(mixed);require(m3&&clvs_frozen_flat(m3)!=clvs_frozen_flat(m1));
    require(indexv(m3,integer(0))->i()==100&&indexv(m2,integer(0))->i()==0);
    m1->a()[0]=integer(99);require(!clvs_frozen_flat(m1)&&indexv(m1,integer(0))->i()==99&&indexv(m2,integer(0))->i()==0);
    auto shallow=m2->clone();require(!clvs_frozen_flat(m2)&&m2->a()[1]==shallow->a()[1]);
    auto shared_leaf=old_items[0];require(!clvs_flat_snapshot(mixed));shared_leaf.reset();
    auto dct=val("dct");
    for(int i=0;i<64;i++)dictput(dct,text("k"+to_string(i)),num(i+.5));
    auto d1=clvs_flat_snapshot(dct),d2=clvs_flat_snapshot(dct);
    require(d1&&d2&&clvs_frozen_flat(d1)==clvs_frozen_flat(d2));
    require(clvs_collection_size(d1)==64&&contains(d1,text("k2"))&&indexv(d1,text("k2"))->d()==2.5&&clvs_frozen_flat(d1));
    dictput(d1,text("k2"),num(99.5));require(!clvs_frozen_flat(d1)&&indexv(d2,text("k2"))->d()==2.5);
    dictput(dct,text("k2"),num(42.5));auto d3=clvs_flat_snapshot(dct);
    require(d3&&indexv(d3,text("k2"))->d()==42.5&&indexv(d2,text("k2"))->d()==2.5);
    auto st=gc_make<LVSTypedSet>("string");
    for(int i=0;i<64;i++)clvs_set_add(st,text("value"+to_string(i)));
    auto st1=clvs_flat_snapshot(st),st2=clvs_flat_snapshot(st);
    require(st1&&st2&&clvs_frozen_flat(st1)==clvs_frozen_flat(st2)&&dynamic_cast<LVSTypedSet*>(st1.get())->element_type=="string");
    require(contains(st1,text("value5"))&&clvs_frozen_flat(st1));
    clvs_set_add(st1,text("other"));require(!clvs_frozen_flat(st1)&&contains(st1,text("other"))&&!contains(st2,text("other")));
    // Native SDK exposure still materializes the canonical legacy storage.
    auto native=val("dct");dictput(native,integer(1),integer(2));clvs_external_native=true;
    auto& raw=native->dict();raw[0].second=integer(7);require(indexv(native,integer(1))->i()==7);
    return 0;
}

