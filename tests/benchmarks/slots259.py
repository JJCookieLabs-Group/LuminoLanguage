"""Scope-safe generic name-slot regressions and A/B timings (LUMINO_VM=0)."""
import argparse
import json
import re
import statistics
import tempfile
from pathlib import Path
from generic258 import CASES, BENCH, HEAD, run, N

SLOTS = {
    "hit_and_miss_counts": '''
var x:(int)=0
var hits:(int)=rescon.lvm_slot_hits()
var misses:(int)=rescon.lvm_slot_misses()
var g0:(int)=rescon.lvm_generic_loops()
var v0:(int)=rescon.vm_loops()
var i0:(int)=rescon.lvm_instructions()
while(x<50):{x++}
var i1:(int)=rescon.lvm_instructions()
assert(x==50)
assert(rescon.lvm_generic_loops()==g0+1 AND rescon.vm_loops()==v0)
if(rescon.lvm_slot_hits()>hits):{
    assert(rescon.lvm_slot_hits()-hits==100)
    assert(rescon.lvm_slot_misses()-misses==1)
}
else():{
    assert(rescon.lvm_slot_misses()==misses AND i1-i0>=250)
}
''',
    # String mutation resists the pure-scalar loop and deliberately exercises
    # the original lexical slot cache; retain exact hit/miss verification.
    "legacy_slot_fallback_counts": '''
var x:(int)=0
var s:(string)=""
var hits:(int)=rescon.lvm_slot_hits()
var misses:(int)=rescon.lvm_slot_misses()
while(x<50):{s+="a" x++}
assert(x==50 AND s.len()==50)
assert(rescon.lvm_slot_hits()-hits==149)
assert(rescon.lvm_slot_misses()-misses==2)
''',
    "short_circuit_missing_names": '''
var x:(int)=0
while(x<8):{
    if(FALSE AND unknown_name):{raise("unreachable")}
    if(TRUE OR unknown_name):{x++}
}
assert(x==8)
''',
    "untaken_missing_branch": '''
var x:(int)=0
while(x<3):{
    if(x>9):{missing++}
    x++
}
assert(x==3)
''',
    "nested_shadowing": '''
var i:(int)=90
var n:(int)=100
var total:(int)=0
list items:(int)=[1,2,3]
for(i:(int)=0,i<4,i++):{
    total+=i
    for(i:(int)=0,i<3,i++):{total+=i}
    for(n:(int) in items):{total+=n}
    total+=i
}
assert(total==48 AND i==90 AND n==100)
''',
    "scope_reuse_across_function_calls": '''
lumlan.defin("increment",(x:(int)),return:(int)):{
    var n:(int)=0
    while(n<5):{x++ n++}
    return x
}
assert(function("increment",(1,))==6)
assert(function("increment",(100,))==105)
assert(function("increment",(-4,))==1)
''',
    "dynamic_deletion_and_redeclare": '''
var x:(int)=7
var i:(int)=0
var hits:(int)=rescon.lvm_slot_hits()
while(i<3):{
    i++
    x.del()
    var x:(global,int)=i
}
assert(x==3)
assert(rescon.lvm_slot_hits()==hits)
''',
    "caught_missing_name": '''
var x:(int)=0
var caught:(bool)=FALSE
try:{
    while(x<5):{
        x++
        if(x==3):{missing++}
    }
}except():{caught=TRUE}
assert(caught AND x==3)
while(x<9):{x++}
assert(x==9)
''',
    "caught_constant": '''
var c:(const,int)=3
var x:(int)=0
var caught:(bool)=FALSE
try:{
    while(x<5):{
        x++
        if(x==2):{c=9}
    }
}except():{caught=TRUE}
assert(caught AND c==3 AND x==2)
''',
    "uninitialized_read": '''
var x:(int)
var i:(int)=0
var caught:(bool)=FALSE
try:{
    while(i<2):{
        i++
        if(i==2):{i+=x}
    }
}except():{caught=TRUE}
assert(caught AND i==2)
''',
    "return_unwind": '''
lumlan.defin("first",(x:(int)),return:(int)):{
    while(x<100):{x++ if(x%3==0):{return x}}
    return x
}
assert(function("first",(1,))==3 AND function("first",(7,))==9)
var x:(int)=0
while(x<4):{x++}
assert(x==4)
''',
    "call_in_loop_fallback": '''
var x:(int)=0
lumlan.defin("step",(),return:(VOID)):{x++}
var hits:(int)=rescon.lvm_slot_hits()
while(x<5):{function("step",())}
assert(x==5 AND rescon.lvm_slot_hits()==hits)
''',
    "lazy_resolver_fallback": '''
addm //slot_fixture//
var result:(int)=from #slot_fixture# use {run_fixture(FALSE)}
assert(result==10)
result=from #slot_fixture# use {run_fixture(FALSE)}
assert(result==10)
from //slot_fixture// load {run_fixture}
assert(run_fixture(TRUE)==10)
''',
}
def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("candidate",type=Path)
    parser.add_argument("--baseline",type=Path)
    parser.add_argument("--samples",type=int,default=5)
    args=parser.parse_args()
    candidate=args.candidate.resolve()
    with tempfile.TemporaryDirectory() as tmp:
        root=Path(tmp)
        (root/"slot_fixture.lmno").write_text('''addm //lumlan//
addm //rescon//
lumlan.init()
rescon.init()
var late:(int)=2
lumlan.defin("run_fixture",(expect_cached:(bool)),return:(int)):{
    var x:(int)=0
    var i:(int)=0
    var s:(string)=""
    var before:(int)=rescon.lvm_slot_hits()
    while(i<5):{s+="a" x+=late i++}
    assert(s.len()==5)
    if(expect_cached):{assert(rescon.lvm_slot_hits()>before)}
    else():{assert(rescon.lvm_slot_hits()==before)}
    return x
}
''',encoding="utf-8")
        failures=[]
        for name,src in SLOTS.items():
            try:
                for clvs in ("1","0"):
                    run(candidate,name,src,root,clvs,"0")
                print("SLOTS_PASS",name,flush=True)
            except Exception as exc:
                failures.append(name)
                print("SLOTS_FAIL",name,str(exc),flush=True)
        for name,src in CASES.items():
            try:
                run(candidate,name,src,root,"1","0")
            except Exception as exc:
                failures.append(name)
                print("SLOTS_FAIL",name,str(exc),flush=True)
        for name,(setup,body,verify) in BENCH.items():
            start=setup+'''
var b_opt:(int)=rescon.vm_loops()
var b_gen:(int)=rescon.lvm_generic_loops()
'''
            timed='''
var start:(float)=time.start()
'''+body+'''
var elapsed:(float)=time.end(start)
'''+verify+'''
lumlan.cprint("BENCH ",elapsed," ",rescon.vm_loops()-b_opt," ",rescon.lvm_generic_loops()-b_gen,"\\n")
'''
            versions=[("2.5.8",args.baseline),("2.5.9",candidate)]
            versions=[(label,exe.resolve()) for label,exe in versions if exe is not None]
            samples={label:[] for label,_ in versions}
            results={}
            for repeat in range(args.samples):
                for label,exe in (versions if repeat%2==0 else list(reversed(versions))):
                    extra='var before:(int)=rescon.lvm_slot_hits()\nvar logical_before:(int)=rescon.lvm_instructions()\n' if label=="2.5.9" else ""
                    report='lumlan.cprint("SLOTS ",rescon.lvm_slot_hits()-before,"\\n")\nlumlan.cprint("LOGICAL ",rescon.lvm_instructions()-logical_before,"\\n")\n' if label=="2.5.9" else ""
                    out=run(exe,name,start+extra+timed+report,root)
                    m=re.search(r"BENCH ([\d.eE+-]+) (\d+) (\d+)",out)
                    assert m and int(m[2])==0 and int(m[3])>=1,(name,out)
                    samples[label].append(float(m[1]))
                    data={"median_s":statistics.median(samples[label]),"optimized":int(m[2]),"generic":int(m[3])}
                    if label=="2.5.9":
                        hit=re.search(r"SLOTS (\d+)",out)
                        assert hit,(name,out)
                        data["slot_hits"]=int(hit[1])
                        logical=re.search(r"LOGICAL (\d+)",out)
                        assert logical,(name,out)
                        data["logical_instructions"]=int(logical[1])
                        adaptive_scalar=name in ("while_int","for_int","branch","any_recurrence")
                        if adaptive_scalar:
                            assert data["slot_hits"]>0 or data["logical_instructions"]>=N*4,(name,out)
                        else:
                            should_hit=name not in ("function","string_format")
                            assert (data["slot_hits"]>0)==should_hit,(name,out)
                    results[label]=data
            print("SLOTS_RESULT",json.dumps({"name":name,**results}),flush=True)
        print("SLOTS_COMPLETE", len(SLOTS)+len(CASES)-len(failures), "/",len(SLOTS)+len(CASES),flush=True)
        if failures: raise AssertionError(f"Failed cases: {failures}")
if __name__=="__main__":
    main()
