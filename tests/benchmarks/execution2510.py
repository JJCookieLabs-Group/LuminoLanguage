"""Dynamic register execution parity and same-runner benchmarks."""
import argparse
import json
import re
import statistics
import tempfile
from pathlib import Path
from generic258 import CASES, BENCH, run, recurrence, N

REGRESSIONS = {
    "register_calls": '''
lumlan.defin("step",(x:(int),i:(int)),return:(int)):{return (x*17+i)%1000003}
var before:(int)=rescon.lvm_register_calls()
var ops:(int)=rescon.lvm_register_ops()
assert(function("step",(1,2))==19)
assert(rescon.lvm_register_calls()>before AND rescon.lvm_register_ops()>ops)
''',
    "register_linear": '''
var x:(int)=1
var before:(int)=rescon.lvm_register_execs()
var generic_before:(int)=rescon.lvm_generic_loops()
var optimized_before:(int)=rescon.vm_loops()
var logical_before:(int)=rescon.lvm_instructions()
for(i:(int)=0,i<5,i++):{x=(x*17+i)%1000003}
var logical_after:(int)=rescon.lvm_instructions()
assert(x==''' + str(recurrence(5)) + ''')
assert(rescon.vm_loops()==optimized_before)
assert(rescon.lvm_generic_loops()==generic_before+1)
assert(rescon.lvm_register_execs()>before OR logical_after-logical_before>=50)
''',
    "branch_return": '''
lumlan.defin("choose",(x:(int)),return:(int)):{
    if(x<0):{return -x}
    else(if(x==0)):{return 10}
    else():{return x+1}
}
var before:(int)=rescon.lvm_register_calls()
assert(function("choose",(-3,))==3)
assert(function("choose",(0,))==10)
assert(function("choose",(9,))==10)
assert(rescon.lvm_register_calls()-before==3)
''',
    "lexical_capture_rebinding": '''
var offset:(int)=7
lumlan.defin("shift",(x:(int)),return:(int)):{return x+offset}
var before:(int)=rescon.lvm_register_calls()
assert(function("shift",(3,))==10)
offset=9
assert(function("shift",(3,))==12)
offset.del()
var offset:(int)=100
assert(function("shift",(3,))==103)
if(TRUE):{
    var offset:(int)=0
    assert(function("shift",(3,))==103)
}
assert(rescon.lvm_register_calls()-before==4)
''',
    "overflow_bigint": '''
lumlan.defin("big",(x:(int)),return:(int)):{return (x+1)*2-1}
assert(function("big",(9223372036854775807,))==18446744073709551615)
assert(function("big",(-9223372036854775808,))==-18446744073709551615)
var x:(int)=9223372036854775807
x=(x+1)*2-1
assert(x==18446744073709551615)
''',
    "floor_mod_negative": '''
lumlan.defin("mod",(x:(int),y:(int)),return:(int)):{return (x%y)*100+x/%y}
assert(function("mod",(-9,4))==297)
assert(function("mod",(9,-4))==-303)
assert(function("mod",(-9223372036854775808,-1))==9223372036854775808)
''',
    "float_order_and_division": '''
lumlan.defin("f",(x:(float),y:(float)),return:(float)):{return (x+y)-x}
assert(function("f",(1e16,1.0))==0.0)
lumlan.defin("d",(x:(int),y:(int)),return:(float)):{return (x+1)/y}
assert(function("d",(2**2048-1,2**2047))==2.0)
''',
    "float_special_and_error": '''
lumlan.defin("f",(x:(float)),return:(bool)):{return (x*2.0)>0.0}
var caught:(bool)=FALSE
try:{function("f",(1e308,))}except():{caught=TRUE}
assert(caught)
var x:(int)=10
caught=FALSE
try:{x=(x+1)/(x-x)}except():{caught=TRUE}
assert(caught AND x==10)
''',
    "mixed_exact_compare": '''
lumlan.defin("cmp",(a:(any),b:(any)),return:(bool)):{return a>b}
assert(function("cmp",(9007199254740993,9007199254740992.0)))
assert(NOT function("cmp",(9007199254740992.0,9007199254740993)))
''',
    "dynamic_type_fallback": '''
lumlan.defin("join",(a:(any),b:(any)),return:(any)):{return a+b}
assert(function("join",(2,3))==5)
assert(function("join",(2,0.5))==2.5)
assert(function("join",("a","b"))=="ab")
assert(function("join",([1],[2]))==[1,2])
''',
    "alias_identity": '''
lumlan.defin("identity",(x:(any)),return:(any)):{return x}
list a=[1,2]
var b:(any)=function("identity",(a,))
b.append(3)
assert(a==[1,2,3])
var x:(int)=100
var y:(int)=function("identity",(x,))
x++
assert(x==101 AND y==100)
''',
    "short_circuit_undefined": '''
lumlan.defin("skip",(flag:(bool)),return:(bool)):{return flag OR missing}
assert(function("skip",(TRUE,)))
var caught:(bool)=FALSE
try:{function("skip",(FALSE,))}except():{caught=TRUE}
assert(caught)
''',
    "call_with_effects": '''
var x:(int)=0
lumlan.defin("effect",(),return:(int)):{x++ return x}
lumlan.defin("two",(a:(int),b:(int)),return:(int)):{return a*10+b}
assert(function("two",(function("effect",()),function("effect",())))==12)
assert(x==2)
''',
    "format_utf8": r'''
var value:(int)=-9223372036854775808
var big:(int)=9223372036854775808
var s:(string)="é🙂\f{value}/\f{big}/\f{TRUE}"
assert(s=="é🙂-9223372036854775808/9223372036854775808/TRUE")
assert("".len()==0 AND "é🙂".len()==2 AND "abc".len()==3)
''',
}
EXTRA_BENCH = {
    "captured_function": ('var offset:(int)=1\nlumlan.defin("step",(x:(int)),return:(int)):{return x+offset}\nvar x:(int)=0',
                          f'for(i:(int)=0,i<{N},i++):{{x=function("step",(x,))}}', f"assert(x=={N})"),
    "branch_function": ('lumlan.defin("step",(x:(int)),return:(int)):{if(x%2==0):{return x+1}else():{return x+2}}\nvar x:(int)=0',
                        f'for(i:(int)=0,i<{N},i++):{{x=function("step",(x,))}}', f"assert(x=={2*N-1})"),
}
def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("candidate",type=Path)
    parser.add_argument("--baseline",type=Path)
    parser.add_argument("--samples",type=int,default=5)
    args=parser.parse_args()
    candidate=args.candidate.resolve()
    failures=[]
    with tempfile.TemporaryDirectory() as tmp:
        root=Path(tmp)
        for label,source in {**CASES,**REGRESSIONS}.items():
            try:
                for clvs in ("1","0"):
                    run(candidate,label,source,root,clvs,"0")
                print("EXEC_PASS",label,flush=True)
            except Exception as e:
                failures.append(label)
                print("EXEC_FAIL",label,str(e),flush=True)
        for name,(setup,body,verify) in {**BENCH,**EXTRA_BENCH}.items():
            common=setup+'''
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
            versions=[("2.5.9",args.baseline),("2.5.10",candidate)]
            versions=[(label,exe.resolve()) for label,exe in versions if exe is not None]
            samples={label:[] for label,_ in versions}
            results={}
            try:
                for repeat in range(args.samples):
                    for label,exe in (versions if repeat%2==0 else list(reversed(versions))):
                        prefix='var r0:(int)=rescon.lvm_register_execs()\nvar c0:(int)=rescon.lvm_register_calls()\nvar o0:(int)=rescon.lvm_register_ops()\nvar i0:(int)=rescon.lvm_instructions()\n' if label=="2.5.10" else ""
                        suffix='lumlan.cprint("REG ",rescon.lvm_register_execs()-r0," ",rescon.lvm_register_calls()-c0," ",rescon.lvm_register_ops()-o0,"\\n")\nlumlan.cprint("LOGICAL ",rescon.lvm_instructions()-i0,"\\n")\n' if label=="2.5.10" else ""
                        out=run(exe,name,common+prefix+timed+suffix,root)
                        m=re.search(r"BENCH ([\d.eE+-]+) (\d+) (\d+)",out)
                        assert m and int(m[2])==0 and int(m[3])>=1,(name,out)
                        samples[label].append(float(m[1]))
                        result={"median_s":statistics.median(samples[label]),"optimized":int(m[2]),"generic":int(m[3])}
                        if label=="2.5.10":
                            reg=re.search(r"REG (\d+) (\d+) (\d+)",out)
                            assert reg,(name,out)
                            result.update(dict(zip(("register_execs","register_calls","register_ops"),map(int,reg.groups()))))
                            # The 2.6.1 adaptive Generic backend can execute the
                            # recurrence without entering the legacy register executor.
                            # Retain exact result verification, Generic-only coverage,
                            # and logical instruction accounting; function/float tests
                            # must still exercise the actual legacy register path.
                            logical=re.search(r"LOGICAL (\d+)",out)
                            assert logical,(name,out)
                            result["logical_instructions"]=int(logical[1])
                            if name=="any_recurrence":
                                assert result["register_ops"]>0 or result["logical_instructions"]>=N*10,(name,out)
                            if name in ("float_recurrence","function","captured_function","branch_function"):
                                assert result["register_ops"]>0,(name,out)
                        results[label]=result
                print("EXEC_RESULT",json.dumps({"name":name,**results}),flush=True)
            except Exception as e:
                failures.append(name)
                print("EXEC_FAIL",name,str(e),flush=True)
        print("EXEC_COMPLETE",len(CASES)+len(REGRESSIONS)+len(BENCH)+len(EXTRA_BENCH)-len(failures),"/",len(CASES)+len(REGRESSIONS)+len(BENCH)+len(EXTRA_BENCH),flush=True)
        if failures: raise AssertionError(f"Failed cases: {failures}")
if __name__=="__main__":
    main()
