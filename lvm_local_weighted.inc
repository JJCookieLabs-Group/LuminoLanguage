struct RawWeightedLoop {
    struct Weight{int64_t delta=0;uint64_t ops=0;};
    size_t entry=0,end=0;
    uint16_t source=0,accumulator=0;
    std::array<Weight,256> single{};
    vector<pair<string,Weight>> multi;
    Weight other;
};
static vector<uint16_t> raw_local_reads(const RawLocalInstruction& inst){
    using O=lvm_local::Op;const auto& i=inst.in;
    switch(i.op){
    case O::Move:case O::Not:case O::Neg:case O::JumpFalse:case O::JumpTrue:case O::BranchStringSet:case O::EachStart:return {i.a};
    case O::Binary:case O::Index:case O::BranchCompare:case O::BranchModZero:case O::EachNext:return {i.a,i.b};
    case O::Member:if(inst.member==RawLocalInstruction::Append)return {i.b,inst.arg};return {i.b};
    case O::Return:return {i.d};
    default:return {};
    }
}
static optional<RawWeightedLoop> raw_weighted_loop(const RawLocalPlan& p,size_t start){
    using O=lvm_local::Op;using B=lvm_local::Bin;using T=lvm_local::Type;using R=RawLocalValue;
    auto& v=p.instructions;if(start+3>=v.size()||v[start].in.op!=O::EachStart||
       v[start+1].in.op!=O::LoopStart||v[start+2].in.op!=O::EachNext)return {};
    const auto& init=v[start].in;const auto& each=v[start+2].in;size_t top=start+2,end=each.jump;
    if(each.a!=init.d||each.b!=init.b||end<=top+1||end>v.size()||v[end-1].in.op!=O::Jump||v[end-1].in.jump!=top)return {};
    vector<optional<R>> literals(p.types.size());vector<uint16_t> scratch{init.d,init.b,each.d};
    optional<uint16_t> acc;vector<string> groups;
    for(size_t j=top+1;j<end;++j){
        const auto& ins=v[j];const auto& i=ins.in;
        switch(i.op){
        case O::Const:if(literals[i.d]||i.d==each.d||(ins.constant.kind!=R::Int&&ins.constant.kind!=R::Str))return {};
            literals[i.d]=ins.constant;scratch.push_back(i.d);if(ins.constant.kind==R::Str&&ins.constant.s.size()!=1)groups.emplace_back(ins.constant.s);break;
        case O::BranchStringSet:if(i.a!=each.d||i.jump<=j||i.jump>=end)return {};
            for(auto& text:ins.table->multi)groups.push_back(text);break;
        case O::BranchCompare:if(i.jump<=j||i.jump>=end||(i.binary!=B::Eq&&i.binary!=B::Ne)||
            !((i.a==each.d&&literals[i.b]&&literals[i.b]->kind==R::Str)||(i.b==each.d&&literals[i.a]&&literals[i.a]->kind==R::Str)))return {};break;
        case O::Binary:if(i.a!=i.d||i.d==each.d||i.d==init.d||i.d==init.b||
            !literals[i.b]||literals[i.b]->kind!=R::Int||
            (i.binary!=B::Add&&i.binary!=B::Sub)||p.types[i.d]!=T::Int||
            (acc&&*acc!=i.d))return {};acc=i.d;break;
        case O::Jump:if(i.jump!=top&&(i.jump<=j||i.jump>=end))return {};break;
        case O::Nop:break;
        default:return {};
        }
    }
    if(!acc||std::find(scratch.begin(),scratch.end(),*acc)!=scratch.end())return {};
    // Compiler-created temporaries may not escape the recognized loop even
    // through an outer backedge. The only visible local write is accumulator.
    for(size_t j=0;j<v.size();++j)if(j<start||j>=end)
        for(auto r:raw_local_reads(v[j]))if(std::find(scratch.begin(),scratch.end(),r)!=scratch.end())return {};
    for(size_t j=0;j<v.size();++j)if(j<start||j>=end){
        auto& i=v[j].in;switch(i.op){case O::Jump:case O::JumpFalse:case O::JumpTrue:case O::BranchCompare:case O::BranchModZero:case O::BranchStringSet:case O::EachNext:
        if(i.jump>start&&i.jump<end)return {};break;default:break;}
    }
    RawWeightedLoop plan;plan.entry=start;plan.end=end;plan.source=init.a;plan.accumulator=*acc;
    auto classify=[&](std::string_view group)->optional<RawWeightedLoop::Weight>{
        vector<bool> seen(literals.size(),false);RawWeightedLoop::Weight w;size_t j=top+1;bool wrote=false;
        while(j!=top){if(j<top+1||j>=end)return {};auto& ins=v[j];auto& i=ins.in;++w.ops;++j;
            switch(i.op){
            case O::Const:seen[i.d]=true;break;
            case O::BranchStringSet:{auto& t=*ins.table;bool yes=group.size()==1?t.ascii[static_cast<unsigned char>(group[0])]!=0:std::find(t.multi.begin(),t.multi.end(),group)!=t.multi.end();if(!yes)j=i.jump;break;}
            case O::BranchCompare:{uint16_t l=i.a==each.d?i.b:i.a;if(!seen[l])return {};bool yes=(group==literals[l]->s)==(i.binary==B::Eq);if(!yes)j=i.jump;break;}
            case O::Binary:if(wrote||!seen[i.b])return {};w.delta=literals[i.b]->n;if(i.binary==B::Sub){if(w.delta==INT64_MIN)return {};w.delta=-w.delta;}wrote=true;break;
            case O::Jump:j=i.jump;break;case O::Nop:break;default:return {};
            }
        }
        ++w.ops;return w; // EachNext for this actual character
    };
    for(unsigned i=0;i<256;++i){char c=static_cast<char>(i);auto w=classify(std::string_view(&c,1));if(!w)return {};plan.single[i]=*w;}
    std::sort(groups.begin(),groups.end());groups.erase(std::unique(groups.begin(),groups.end()),groups.end());
    for(const auto& group:groups){auto w=classify(group);if(!w)return {};plan.multi.push_back({group,*w});}
    string unmatched="\x01\x80";while(std::find(groups.begin(),groups.end(),unmatched)!=groups.end())unmatched+='\x80';
    auto w=classify(unmatched);if(!w)return {};plan.other=*w;return plan;
}
