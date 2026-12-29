#if (defined(__linux__) || defined(_WIN32)) && defined(__x86_64__) && !defined(__EMSCRIPTEN__)
#include "lvm_local_weighted.inc"
// Optional x64 emitter for verified, isolated local-register programs.
// The frame has no references to mutable language objects. Every generated
// branch is patched to an instruction boundary or a fixed failure epilogue.
// Pages are writable only during emission, executable only after protection.
struct RawJitFrame {
    RawLocalValue* regs;
    vector<vector<int64_t>>* lists;
    const RawLocalPlan* plan;
    const vector<RawWeightedLoop>* weighted=nullptr;
    int64_t result=0;
    uint64_t ops=0,loops=0,calls=0;
};
static int raw_jit_helper(RawJitFrame* frame,unsigned pos) noexcept {
    using O=lvm_local::Op;using B=lvm_local::Bin;using T=lvm_local::Type;using R=RawLocalValue;
    try{
        auto* r=frame->regs;auto& lists=*frame->lists;
        const auto& inst=frame->plan->instructions.at(pos);const auto& i=inst.in;
        auto put=[&](uint16_t d,int64_t n,R::Kind k=R::Int){r[d].n=n;r[d].kind=k;};
        if(i.op==O::EachStart&&frame->weighted){
            for(const auto& loop:*frame->weighted)if(loop.entry==pos){
                auto& a=r[loop.accumulator];auto& source=r[loop.source];if(a.kind!=R::Int||source.kind!=R::Str)return 0;
                int64_t total=a.n;uint64_t ops=2;
                for(size_t j=0;j<source.s.size();){
                    size_t end=j+1;while(end<source.s.size()&&(static_cast<unsigned char>(source.s[end])&0xc0)==0x80)++end;
                    auto weight=loop.other;
                    if(end==j+1)weight=loop.single[static_cast<unsigned char>(source.s[j])];
                    else {auto group=source.s.substr(j,end-j);for(const auto& item:loop.multi)if(group==item.first){weight=item.second;break;}}
                    if(__builtin_add_overflow(total,weight.delta,&total))return 0;ops+=weight.ops;j=end;
                }
                a.n=total;frame->ops+=ops;++frame->loops;return 2;
            }
        }
        switch(i.op){
        case O::Const:r[i.d]=inst.constant;return 1;
        case O::Move:if((r[i.a].kind==R::List&&inst.type==T::Any)||!raw_local_coerce(r[i.d],r[i.a],inst.type))return 0;return 1;
        case O::Binary:{bool yes;if(!raw_local_compare(i.binary,r[i.a],r[i.b],yes)||(inst.type!=T::Any&&inst.type!=T::Bool))return 0;put(i.d,yes,R::Bool);return 1;}
        case O::BranchCompare:{bool yes;if(!raw_local_compare(i.binary,r[i.a],r[i.b],yes))return 0;return yes?1:2;}
        case O::BranchStringSet:{const auto& x=r[i.a];if(x.kind!=R::Str)return 0;const auto& table=*inst.table;
            bool match=x.s.size()==1?table.ascii[static_cast<unsigned char>(x.s[0])]!=0:std::find(table.multi.begin(),table.multi.end(),x.s)!=table.multi.end();return match?1:2;}
        case O::List:lists.at(i.a).clear();put(i.d,i.a,R::List);return 1;
        case O::Index:{auto& a=r[i.a];auto& b=r[i.b];if(a.kind!=R::List||b.kind!=R::Int)return 0;const auto& v=lists.at(a.n);auto n=b.n;if(n<0)n+=static_cast<int64_t>(v.size());if(n<0||static_cast<uint64_t>(n)>=v.size())return 0;put(i.d,v[n]);return 1;}
        case O::Member:{auto& a=r[i.b];if(a.kind!=R::List)return 0;auto& v=lists.at(a.n);
            switch(inst.member){case RawLocalInstruction::Length:put(i.d,static_cast<int64_t>(v.size()));return 1;
            case RawLocalInstruction::Append:if(r[inst.arg].kind!=R::Int||v.size()>=1048576)return 0;v.push_back(r[inst.arg].n);put(i.d,0,R::Void);return 1;
            case RawLocalInstruction::Sort:std::sort(v.begin(),v.end());put(i.d,0,R::Void);return 1;
            case RawLocalInstruction::Reverse:std::reverse(v.begin(),v.end());put(i.d,0,R::Void);return 1;
            default:return 0;}}
        case O::EachStart:if(r[i.a].kind!=R::Str)return 0;r[i.d]=r[i.a];put(i.b,0);return 1;
        case O::EachNext:{const auto& s=r[i.a].s;size_t p=static_cast<size_t>(r[i.b].n);if(p>=s.size())return 2;
            size_t end=p+1;while(end<s.size()&&(static_cast<unsigned char>(s[end])&0xc0)==0x80)++end;
            r[i.d].kind=R::Str;r[i.d].s=s.substr(p,end-p);put(i.b,static_cast<int64_t>(end));return 1;}
        default:return 0;
        }
    }catch(...){return 0;}
}
struct RawX64 {
    using O=lvm_local::Op;using B=lvm_local::Bin;using T=lvm_local::Type;using R=RawLocalValue;
    vector<unsigned char> bytes;
    vector<size_t> positions;
    vector<RawWeightedLoop> weighted;
    struct Patch{size_t at,target;};vector<Patch> patches;
    static constexpr size_t fail=SIZE_MAX,success=SIZE_MAX-1;
    size_t failure_pos=0,success_pos=0;
    void b(std::initializer_list<unsigned char> x){bytes.insert(bytes.end(),x);}
    void u32(uint32_t x){for(unsigned j=0;j<4;++j)bytes.push_back(static_cast<unsigned char>(x>>(8*j)));}
    void u64(uint64_t x){for(unsigned j=0;j<8;++j)bytes.push_back(static_cast<unsigned char>(x>>(8*j)));}
    void dst(size_t target){patches.push_back({bytes.size(),target});u32(0);}
    void jmp(size_t target){b({0xe9});dst(target);}
    void jcc(unsigned char cc,size_t target){b({0x0f,cc});dst(target);}
    static uint32_t slot(uint16_t r,size_t field){return uint32_t(sizeof(R)*r+field);}
    void guard(uint16_t r,R::Kind kind){b({0x41,0x80,0xbc,0x24});u32(slot(r,offsetof(R,kind)));b({static_cast<unsigned char>(kind)});jcc(0x85,fail);}
    void load(uint16_t r,bool rcx=false){b({0x49,0x8b,static_cast<unsigned char>(rcx?0x8c:0x84),0x24});u32(slot(r,offsetof(R,n)));}
    void store(uint16_t r,R::Kind k){b({0x49,0x89,0x84,0x24});u32(slot(r,offsetof(R,n)));b({0x41,0xc6,0x84,0x24});u32(slot(r,offsetof(R,kind)));b({static_cast<unsigned char>(k)});}
    void imm(int64_t n){b({0x48,0xb8});u64(static_cast<uint64_t>(n));}
    void count(size_t field,unsigned n){b({0x49,0x81,0x85});u32(static_cast<uint32_t>(field));u32(n);}
    void helper(unsigned pos,bool branch,size_t target=0){
#ifdef _WIN32
        b({0x4c,0x89,0xe9,0xba});u32(pos); // rcx=r13, edx=position
#else
        b({0x4c,0x89,0xef,0xbe});u32(pos); // rdi=r13, esi=position
#endif
        b({0x48,0xb8});u64(reinterpret_cast<uintptr_t>(&Runtime::raw_jit_helper));b({0xff,0xd0,0x85,0xc0});jcc(0x84,fail);
        if(branch){b({0x83,0xf8,0x02});jcc(0x84,target);}
    }
    static unsigned char false_cc(B op){switch(op){case B::Eq:return 0x85;case B::Ne:return 0x84;case B::Lt:return 0x8d;case B::Le:return 0x8f;case B::Gt:return 0x8e;case B::Ge:return 0x8c;default:return 0;}}
    // Positive operands only on this native route. Signed floor remainder and
    // wide integers deopt without mutating user state, then run the ordinary VM.
    void positive_div(bool remainder){
        b({0x48,0x85,0xc0});jcc(0x88,fail); // a >= 0
        b({0x48,0x85,0xc9});jcc(0x8e,fail); // b > 0
        b({0x31,0xd2,0x48,0xf7,0xf1}); // xor edx,edx; div rcx
        if(remainder)b({0x48,0x89,0xd0});
    }
    // Constant positive divisor reciprocal: q is exact or one below.
    void positive_mod_const(int64_t d,bool remainder){
        b({0x48,0x85,0xc0});jcc(0x88,fail);
        if(d==1){if(remainder)b({0x31,0xc0});return;}
        if(remainder&&(static_cast<uint64_t>(d)&(static_cast<uint64_t>(d)-1))==0){
            b({0x48,0xb9});u64(static_cast<uint64_t>(d)-1);b({0x48,0x21,0xc8});return;
        }
#if defined(__SIZEOF_INT128__)
        auto m=static_cast<uint64_t>((__uint128_t(1)<<64)/static_cast<uint64_t>(d));
        b({0x49,0x89,0xc0,0x48,0xb9});u64(m); // r8=x; rcx=reciprocal
        b({0x48,0xf7,0xe1,0x49,0x89,0xd1,0x48,0xb9});u64(static_cast<uint64_t>(d)); // mul rcx; r9=q
        b({0x48,0x0f,0xaf,0xd1,0x4c,0x89,0xc0,0x48,0x29,0xd0,0x48,0x39,0xc8}); // rem
        // rax = remainder. Correct by one without a control-flow branch.
        if(remainder){b({0x48,0x89,0xc2,0x48,0x29,0xca,0x48,0x39,0xc8,0x48,0x0f,0x43,0xc2});}
        else {b({0x49,0x83,0xd9,0xff,0x4c,0x89,0xc8});} // sbb r9,-1: increment iff rem>=d
#else
        b({0x48,0xb9});u64(static_cast<uint64_t>(d));positive_div(remainder);
#endif
    }
    bool build(const RawLocalPlan& p){
        if(p.instructions.empty()||p.instructions.size()>4096)return false;
        // Only register constants with exactly one static definition are
        // candidates for immediate lowering. Their tag/value is still guarded
        // by the original emitted Const, and they are never caller arguments.
        vector<int> writes(p.types.size(),0);
        vector<optional<int64_t>> constants(p.types.size());
        vector<R::Kind> hinted(p.types.size(),R::Unset);
        for(size_t j=0;j<p.types.size();++j){auto t=p.types[j];if(t==T::Int)hinted[j]=R::Int;else if(t==T::Bool)hinted[j]=R::Bool;else if(t==T::String||t==T::Char)hinted[j]=R::Str;}
        for(const auto& in:p.instructions){auto& i=in.in;switch(i.op){
            case O::Const:++writes[i.d];if(in.constant.kind==R::Int)constants[i.d]=in.constant.n;hinted[i.d]=in.constant.kind;break;
            case O::Move:case O::Neg:case O::Not:case O::Binary:case O::List:case O::Index:case O::Member:++writes[i.d];break;
            case O::EachStart:case O::EachNext:++writes[i.d];++writes[i.b];break;
            case O::Return:if(in.return_to_parent)++writes[in.return_reg];break;default:break;
        }}
        // ID of the parameter registers is always below arity; constants
        // are compiler-created temporaries, not parameter bindings.
        for(size_t j=0;j<writes.size();++j)if(writes[j]!=1)constants[j].reset();
        vector<bool> leader(p.instructions.size()+1,false);leader[0]=true;
        for(size_t k=0;k<p.instructions.size();++k){auto& i=p.instructions[k].in;
            if(i.op==O::Jump||i.op==O::JumpFalse||i.op==O::JumpTrue||i.op==O::BranchCompare||i.op==O::BranchModZero||i.op==O::BranchStringSet||i.op==O::EachNext||(i.op==O::Return&&p.instructions[k].return_to_parent)){
                if(i.jump>p.instructions.size())return false;leader[i.jump]=leader[k+1]=true;
            }else if(i.op==O::Return)leader[k+1]=true;
        }
        for(size_t k=0;k<p.instructions.size();++k)if(auto loop=raw_weighted_loop(p,k)){
            leader[k]=true;leader[k+1]=true;leader[loop->end]=true;weighted.push_back(std::move(*loop));
        }
        // Prologue preserves nonvolatile registers and ABI stack alignment.
        b({0x41,0x54,0x41,0x55});
#ifdef _WIN32
        b({0x48,0x83,0xec,0x28,0x49,0x89,0xcd});
#else
        b({0x48,0x83,0xec,0x08,0x49,0x89,0xfd});
#endif
        b({0x4d,0x8b,0xa5});u32(offsetof(RawJitFrame,regs));
        positions.resize(p.instructions.size()+1);
        for(size_t k=0;k<p.instructions.size();++k){
            positions[k]=bytes.size();const auto& in=p.instructions[k];const auto& i=in.in;
            if(leader[k]){size_t end=k+1;while(end<p.instructions.size()&&!leader[end])++end;count(offsetof(RawJitFrame,ops),static_cast<unsigned>(end-k));}
            switch(i.op){
            case O::Const:if(in.constant.kind==R::Int||in.constant.kind==R::Bool||in.constant.kind==R::Void){imm(in.constant.n);store(i.d,in.constant.kind);}else helper(k,false);break;
            case O::Move:
                if(in.type==T::Int||in.type==T::Bool){auto kind=in.type==T::Int?R::Int:R::Bool;guard(i.a,kind);load(i.a);store(i.d,kind);}
                else helper(k,false);break;
            case O::Binary:{
                if(i.binary>=B::Eq&&i.binary<=B::Ge){helper(k,false);break;}
                if(in.type!=T::Int&&in.type!=T::Any)return false;
                guard(i.a,R::Int);guard(i.b,R::Int);load(i.a);
                // Immediate path still checks the divisor register: that
                // preserves correctness even on unusual control flow.
                if((i.binary==B::Mod||i.binary==B::FloorDiv)&&constants[i.b]&&*constants[i.b]>0){
                    load(i.b,true);b({0x49,0xb8});u64(static_cast<uint64_t>(*constants[i.b]));b({0x4c,0x39,0xc1});jcc(0x85,fail);
                    positive_mod_const(*constants[i.b],i.binary==B::Mod);
                }else{load(i.b,true);switch(i.binary){
                    case B::Add:b({0x48,0x01,0xc8});jcc(0x80,fail);break;
                    case B::Sub:b({0x48,0x29,0xc8});jcc(0x80,fail);break;
                    case B::Mul:b({0x48,0x0f,0xaf,0xc1});jcc(0x80,fail);break;
                    case B::BitAnd:b({0x48,0x21,0xc8});break;
                    case B::BitOr:b({0x48,0x09,0xc8});break;
                    case B::BitXor:b({0x48,0x31,0xc8});break;
                    case B::Mod:case B::FloorDiv:positive_div(i.binary==B::Mod);break;
                    default:return false;
                }}store(i.d,R::Int);break;}
            case O::Neg:guard(i.a,R::Int);load(i.a);b({0x48,0xf7,0xd8});jcc(0x80,fail);store(i.d,R::Int);break;
            case O::Not:
                // The compiler's short circuit temporaries are booleans. If
                // they are not, the interpreter provides the exact semantics.
                guard(i.a,R::Bool);load(i.a);b({0x48,0x85,0xc0,0x0f,0x94,0xc0,0x0f,0xb6,0xc0});store(i.d,R::Bool);break;
            case O::Jump:jmp(i.jump);break;
            case O::JumpFalse:case O::JumpTrue:guard(i.a,R::Bool);load(i.a);b({0x48,0x85,0xc0});jcc(i.op==O::JumpFalse?0x84:0x85,i.jump);break;
            case O::BranchCompare:{
                if(hinted[i.a]==R::Str||hinted[i.b]==R::Str||i.binary==B::Unsupported){helper(k,true,i.jump);break;}
                // Non-string comparisons with unknown types take the helper,
                // unless a declared integer or literal proves a numeric test.
                if(hinted[i.a]!=R::Int&&hinted[i.b]!=R::Int){helper(k,true,i.jump);break;}
                guard(i.a,R::Int);guard(i.b,R::Int);load(i.a);load(i.b,true);b({0x48,0x39,0xc8});auto cc=false_cc(i.binary);if(!cc)return false;jcc(cc,i.jump);break;}
            case O::BranchModZero:guard(i.a,R::Int);guard(i.b,R::Int);load(i.a);load(i.b,true);positive_div(true);b({0x48,0x85,0xc0});jcc(i.binary==B::Eq?0x85:0x84,i.jump);break;
            case O::BranchStringSet:case O::EachNext:helper(k,true,i.jump);break;
            case O::EachStart:{auto w=std::find_if(weighted.begin(),weighted.end(),[&](const RawWeightedLoop& loop){return loop.entry==k;});
                if(w!=weighted.end())helper(k,true,w->end);else helper(k,false);break;}
            case O::List:case O::Index:case O::Member:helper(k,false);break;
            case O::LoopStart:count(offsetof(RawJitFrame,loops),1);break;
            case O::Nop:break;
            case O::Return:{
                auto kind=in.type==T::Int?R::Int:R::Bool;guard(i.d,kind);load(i.d);
                if(in.return_to_parent){store(in.return_reg,kind);count(offsetof(RawJitFrame,calls),1);jmp(i.jump);}
                else{b({0x49,0x89,0x85});u32(offsetof(RawJitFrame,result));jmp(success);}break;}
            default:return false;
            }
        }
        positions.back()=bytes.size();jmp(fail);
        failure_pos=bytes.size();b({0x31,0xc0}); // eax=0
        size_t epilogue_jump=bytes.size();b({0xe9});u32(0);
        success_pos=bytes.size();b({0xb8,1,0,0,0});size_t epilogue=bytes.size();
#ifdef _WIN32
        b({0x48,0x83,0xc4,0x28});
#else
        b({0x48,0x83,0xc4,0x08});
#endif
        b({0x41,0x5d,0x41,0x5c,0xc3});
        auto set=[&](size_t at,size_t to){int64_t delta=static_cast<int64_t>(to)-static_cast<int64_t>(at+4);if(delta<INT32_MIN||delta>INT32_MAX)return false;uint32_t x=static_cast<uint32_t>(delta);for(unsigned j=0;j<4;++j)bytes[at+j]=static_cast<unsigned char>(x>>(8*j));return true;};
        if(!set(epilogue_jump+1,epilogue)||bytes.size()>1024*1024)return false;
        for(auto q:patches){size_t to=q.target==fail?failure_pos:q.target==success?success_pos:q.target<positions.size()?positions[q.target]:SIZE_MAX;if(to==SIZE_MAX||!set(q.at,to))return false;}
        return true;
    }
};
static bool run_raw_jit(const RawLocalPlan& p,RawJitFrame& frame){
    RawX64 emitter;if(!emitter.build(p))return false;frame.weighted=&emitter.weighted;auto size=emitter.bytes.size();
#ifdef _WIN32
    void* memory=VirtualAlloc(nullptr,size,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);if(!memory)return false;
    struct Release{void* m;~Release(){VirtualFree(m,0,MEM_RELEASE);}} release{memory};
    std::memcpy(memory,emitter.bytes.data(),size);DWORD old;if(!VirtualProtect(memory,size,PAGE_EXECUTE_READ,&old))return false;
    if(!FlushInstructionCache(GetCurrentProcess(),memory,size))return false;
#else
    void* memory=mmap(nullptr,size,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);if(memory==MAP_FAILED)return false;
    struct Release{void* m;size_t n;~Release(){munmap(m,n);}} release{memory,size};
    std::memcpy(memory,emitter.bytes.data(),size);if(mprotect(memory,size,PROT_READ|PROT_EXEC)!=0)return false;
    __builtin___clear_cache(static_cast<char*>(memory),static_cast<char*>(memory)+size);
#endif
    using Entry=int(*)(RawJitFrame*);
    return reinterpret_cast<Entry>(memory)(&frame)==1;
}
#endif
