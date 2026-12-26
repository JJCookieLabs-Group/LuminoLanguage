"""Bounded extreme-input audit of the Lumino 2.5.6 runtime."""
import os, sys, json, subprocess, tempfile, time
from pathlib import Path
exe=Path(sys.argv[1]).resolve()
head='addm //lumlan, math, rescon, time//\n#[lumlan, math, rescon, time]#.init()\n'
cases=[]
def check(name,code,expect="OK",kind="correctness"):
    cases.append((name,head+code,expect,kind))
def success(name,code):
    check(name,code+'\nlumlan.cprint("OK")')
def report(name,code,kind="observation"):
    check(name,code,None,kind)
# Numerics: use values with a known mathematical result.
success("bigint_self_division", "var a:(int)=2**2048\nassert(a/a==1.0)")
success("bigint_ratio", "var a:(int)=2**2048\nvar b:(int)=2**2047\nassert(a/b==2.0)")
success("bigint_mixed_division", "var a:(int)=2**1024\nassert(a/2.0==2.0**1023)")
success("negative_bigint_ratio", "var a:(int)=-(2**2048)\nvar b:(int)=2**2047\nassert(a/b==-2.0)")
success("subnormal_literal", "var x:(float)=5e-324\nassert(x==math.nextafter(0.0,1.0))")
success("float_text_roundtrip", "var x:(float)=math.nextafter(1.0,2.0)\nvar y:(float)=x.str.float\nassert(x==y)")
success("huge_ratio_tiny", "var x:(int)=2**1075\nassert(1/x==0.0)")
success("integer_shift_floor_arithmetic", "var x:(int)=-(2**130)-1\nassert((x RSHIFT 64)==x/%(2**64))")
# Structural comparisons, aliases and special values.
success("deep_equal_lists", "var a:(any)=0\nvar b:(any)=0\nfor(i:(int)=0,i<64,i++):{a=[a] b=[b]}\nassert(a==b)")
success("deep_equal_dicts", 'var a:(any)=0\nvar b:(any)=0\nfor(i:(int)=0,i<64,i++):{a={"x":a} b={"x":b}}\nassert(a==b)')
success("cyclic_distinct_equal", "list a=[]\nlist b=[]\na.append(a)\nb.append(b)\nassert(a==b)")
check("nested_ncv_same_list", "list a=[math.nan]\nlumlan.cprint(a==a)", "NCV comparing","expected_error")
check("nested_ncv_distinct_lists", "list a=[math.nan]\nlist b=[math.nan]\nlumlan.cprint(a==b)", "NCV comparing","expected_error")
check("nested_ncv_same_dict", 'dict a={"v":math.inf}\nlumlan.cprint(a==a)',"NCV comparing","expected_error")
check("complex_ncv", "var a:(complex)=complex(math.inf,0)\nlumlan.cprint(a==a)","NCV comparing","expected_error")
report("deepcopy_shared_child", "list a=[1]\nlist b=[a,a]\nvar c:(lst)=b.deepCopy()\nc[0].append(2)\nlumlan.cprint(c[1].len())")
report("typed_slice_mutation", 'list a:(int)=[1,2,3]\nvar b:(any)=a[0:2]\nb.append("x")\nlumlan.cprint(b)')
# Standard slicing should clamp arbitrarily large boundaries, not overflow int64.
success("huge_string_slice", 'var s:(string)="abc"\nassert(s[-(2**100):2**100]==s)')
success("huge_list_slice", 'list a=[1,2,3]\nassert(a[-(2**100):2**100]==a)')
success("sets_xor", "set a={1,2,3}\nset b={2,3,4}\nassert((a XOR b)=={1,4})")
success("set_numeric_mixed_uniqueness", "set a={1,1.0,2**100,(2**100).float}\nassert(a.len()==2)")
# Bounded memory-growth probes, with identical baseline (acyclic values).
for label,body in [
    ("acyclic_list","list x=[]\nx.append(1)"),
    ("cyclic_list","list x=[]\nx.append(x)"),
    ("cyclic_dict",'dict x={}\nx["self"]=x'),
    ("local_function",'lumlan.defin("f",(),int):{return 1}'),
    ("instance",'var x:(C)=C()'),
]:
    setup='lumlan.class(name:(string)="C"):{var value:(int)=1}\n' if label=="instance" else ""
    report("memory_"+label,setup+'var before:(int)=rescon.memory()\nfor(i:(int)=0,i<40000,i++):{'+body+'}\nlumlan.cprint(rescon.memory()-before)',"memory_bytes")
check("repeat_empty_string", 'var s:(string)=""\nvar n:(int)=1000000000\nvar result:(string)=s*n\nlumlan.cprint(result.len())',"0","bounded_time")
check("repeat_empty_list", 'list a=[]\nvar n:(int)=1000000000\nvar result:(lst)=a*n\nlumlan.cprint(result.len())',"0","bounded_time")
# Imports; cross-module failure, repeated loading, late closures, local scopes.
check("from_load_cycle", 'from //cycle_a// load {a}', "circular","expected_error")
success("from_load_repeated_function_state", 'from //stateful// load {inc}\nassert(inc()==1)\nfor(i:(int)=0,i<4,i++):{from //stateful// load {inc} assert(inc()==i+2)}\nassert(inc()==6)')
success("from_load_nested_local_closure", 'list calls=[]\nfor(i:(int)=0,i<4,i++):{from //stateful// load {inc} calls.append(lambda():inc())}\nassert(calls[0]()==1 AND calls[3]()==2)')
# Repeated failing module init shouldn't mark it initialized.
success("from_load_retry_failure", 'var errors:(int)=0\nfor(i:(int)=0,i<2,i++):{try:{from //broken// load {x}}except():{errors++}}\nassert(errors==2 AND NOT rescon.is_initialized("broken"))')
# Loop with an exception after an NCV-producing operation tests fast-path rollback.
success("float_loop_overflow", 'var x:(float)=1e308\nvar i:(int)=0\nvar caught:(bool)=FALSE\ntry:{while(i<3):{x*=2.0 i++ if(x>0.0):{pass}}}except():{caught=TRUE}\nassert(i==1 AND caught)')
success("gc_collect_cycles", 'assert(rescon.gc_enabled())\nfor(i:(int)=0,i<100,i++):{list a=[] a.append(a)}\nassert(rescon.gc_collect()>=100)')
success("gc_live_cycle", 'list a=[]\na.append(a)\nrescon.gc_collect()\nassert(a[0]==a)\na.clear()')
success("gc_live_closure", 'list calls=[]\nfor(i:(int)=0,i<30,i++):{var x:(int)=i calls.append(lambda():x)}\nrescon.gc_collect()\nassert(calls[3]()==3 AND calls[29]()==29)')
success("gc_live_instance", 'lumlan.class(name:(string)="C"):{var value:(int)=3 lumlan.defin("inc",(),VOID):{self.value++}}\nvar c:(C)=C()\nrescon.gc_collect()\nc.inc()\nassert(c.value==4)')
success("gc_live_mutual_cycle", 'list a=[]\ndict d={}\na.append(d)\nd["a"]=a\nrescon.gc_collect()\nassert(d["a"][0]==d)')
success("gc_tuple_cycle", 'for(i:(int)=0,i<60,i++):{list a=[] tuple t=(a,) a.append(t)}\nassert(rescon.gc_collect()>=120)')
success("bigint_nearest_even", 'var a:(int)=2**2053+2**2000\nvar b:(int)=2**2053\nassert(a/b==1.0)\na+=1\nassert(a/b==math.nextafter(1.0,2.0))')
success("bigint_subnormal_round", 'var a:(int)=2**1075\nassert(3/a==math.nextafter(0.0,1.0)*2)\nassert(1/a==0.0)')
success("massive_empty_repetition", 'assert(""*(2**100)=="")\nlist a=[]\nassert((a*(2**100)).len()==0)')
success("bigint_ratio_typed_loop", 'var a:(int)=2**2048\nvar b:(int)=2**2047\nvar result:(float)=0.0\nfor(i:(int)=0,i<5,i++):{result+=a/b}\nassert(result==10.0)')
success("bigint_mixed_ratio_typed_loop", 'var a:(int)=2**1024\nvar result:(float)=0.0\nfor(i:(int)=0,i<3,i++):{result=a/2.0}\nassert(result==2.0**1023)')
success("bigint_ratio_assign_typed_loop", 'var a:(int)=2**1024\nvar result:(float)=2.0**1023\nfor(i:(int)=0,i<1,i++):{result/=a}\nassert(result==0.5)')
fixtures={
"cycle_a.lmno":"from //cycle_b// load {b}\nvar a:(int)=1",
"cycle_b.lmno":"from //cycle_a// load {a}\nvar b:(int)=2",
"stateful.lmno":'addm //lumlan//\nlumlan.init()\nvar count:(int)=0\nlumlan.defin("inc",(),int):{count++ return count}',
"broken.lmno":'var x:(int)=1\nraise("init failed")'
}
def run(p,vm,clvs):
    started=time.perf_counter()
    try:
        r=subprocess.run([str(exe),str(p)],cwd=p.parent,env=dict(os.environ,LUMINO_VM=vm,LUMINO_CLVS=clvs),capture_output=True,encoding="utf-8",errors="replace",timeout=4)
        return dict(rc=r.returncode,out=r.stdout.strip()[:500],err=r.stderr.strip()[:500],s=round(time.perf_counter()-started,4))
    except subprocess.TimeoutExpired:return dict(rc="TIMEOUT",out="",err="",s=round(time.perf_counter()-started,4))
with tempfile.TemporaryDirectory() as d:
    d=Path(d)
    for name,src in fixtures.items():(d/name).write_text(src,encoding="utf-8")
    failures=0
    for name,src,expect,kind in cases:
        p=d/(name+".lmno");p.write_text(src,encoding="utf-8")
        modes={}
        for vm,clvs in [("1","1"),("0","1"),("0","0")]:
            r=run(p,vm,clvs)
            if expect is not None:r["pass"]=(r["rc"]!=0 and expect.lower() in r["err"].lower()) if kind=="expected_error" else (r["rc"]==0 and r["out"]==expect)
            if kind=="memory_bytes":r["pass"]=r["rc"]==0 and int(r["out"])<8_000_000
            if kind=="bounded_time":r["pass"]=r.get("pass",False) and r["s"]<1.0
            if r.get("pass") is False:failures+=1
            modes[vm+clvs]=r
        print("EXTREME "+json.dumps(dict(name=name,kind=kind,expected=expect,modes=modes)),flush=True)
print("EXTREME_COMPLETE "+str(len(cases)),flush=True)

if failures:sys.exit(1)
