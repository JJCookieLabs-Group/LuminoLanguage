"""Independent loop coverage audit for Lumino 2.5.x. Run: python audit_lvm.py path/to/lumino.exe"""
import json, os, re, statistics, subprocess, sys, tempfile
from pathlib import Path
N=200000
S=N*(N-1)//2
cases=[]
def case(name, setup, body, result, expected, operations=N):
    cases.append((name, setup, body, result, expected, operations))
def loop(body,n=N):
    return f"for (var i:(int)=0,i<{n},i++):{{\n    {body}\n}}"
case("typed_int", "var total:(int)=0", loop("total+=i"), "total", S)
case("any_int", "var total:(any)=0", loop("total+=i"), "total", S)
case("typed_float", "var total:(float)=0.0", loop("total+=0.125"), "total", N/8)
case("any_float","var total:(any)=0.0",loop("total+=0.125"),"total",N/8)
case("any_bool","var total:(any)=FALSE",loop("total=NOT total"),"total","FALSE")
case("nested_foreach","list items:(int)=[]\n"+loop("items.append(i)",100)+"\nvar total:(int)=0",loop("for(x:(int) in items):{total+=x}",2000),"total",2000*4950)
case("or_condition", "var total:(int)=0", loop("if (i<50000 OR i>=150000):{total+=i}"), "total", sum(i for i in range(N) if i<50000 or i>=150000))
case("split_condition", "var total:(int)=0", loop("if (i<50000):{total+=i}else(if(i>=150000)):{total+=i}"), "total", sum(i for i in range(N) if i<50000 or i>=150000))
base="list items:(int)=[]\n"+loop("items.append(i)")+"\nvar total:(int)=0"
case("list_index",base,loop("total+=items[i]"),"total",S)
case("list_foreach",base,"for (item:(int) in items):{total+=item}","total",S)
case("pure_function",'lumlan.defin("inc",(x:(int)),int):{return x+1}\nvar total:(int)=0',loop('total+=function("inc",(i,))'),"total",S+N)
case("global_function",'var delta:(int)=1\nlumlan.defin("inc",(x:(int)),int):{return x+delta}\nvar total:(int)=0',loop('total+=function("inc",(i,))'),"total",S+N)
case("branch_function",'lumlan.defin("choose",(x:(int)),int):{if(x>=0):{return x+1} return x-1}\nvar total:(int)=0',loop('total+=function("choose",(i,))'),"total",S+N)
case("object_method",'lumlan.class(name:(string)="Counter"):{var value:(int)=0 lumlan.defin("inc",(),VOID):{self.value++}}\nvar obj:(Counter)=Counter()',loop("obj.inc()"),"obj.value",N)
case("list_contains", "list items:(int)=[]\n"+loop("items.append(i)",64)+"\nvar total:(int)=0", loop("if (i%128 in items):{total++}"),"total",sum(i%128<64 for i in range(N)))
case("set_contains", "set items:(int)\n"+loop("items.add(i)",64)+"\nvar total:(int)=0", loop("if (i%128 in items):{total++}"),"total",sum(i%128<64 for i in range(N)))
case("dict_index","dict items={}\n"+loop("items[i]=i",64)+"\nvar total:(int)=0",loop("total+=items[i%64]"),"total",sum(i%64 for i in range(N)))
case("dict_key_membership","dict items={}\n"+loop("items[i]=i",64)+"\nvar total:(int)=0",loop("if (i%128 in items):{total++}"),"total",sum(i%128<64 for i in range(N)))
case("dict_keys_contains","dict items={}\n"+loop("items[i]=i",64)+"\nvar total:(int)=0",loop("if (items.keys().contains(i%128)):{total++}"),"total",sum(i%128<64 for i in range(N)))
for size in [64,512,4096,8192]:
    for char,label in [("a","ascii"),("é","utf8")]:
        setup='var word:(string)='+json.dumps(char*size,ensure_ascii=False)+'\nvar total:(int)=0'
        case(f"string_index_{label}_{size}",setup,loop(f'if (word[i%{size}]=="{char}"):{{total++}}',20000),"total",20000,20000)
case("string_foreach_utf8_8192",'var word:(string)='+json.dumps("é"*8192,ensure_ascii=False)+'\nvar total:(int)=0','for (c:(string) in word):{if (c=="é"):{total++}}',"total",8192,8192)
case("while_break","var total:(int)=0","while(TRUE):{total++ if(total==200000):{break}}","total",N)
case("while_continue","var i:(int)=0\nvar total:(int)=0","while(i<200000):{i++ if(i%2==0):{continue} total++}","total",N//2)
exe=Path(sys.argv[1]).resolve()
env=dict(os.environ,LUMINO_VM="1",LUMINO_CLVS="1")
failed=0
required={"any_int","any_float","any_bool","nested_foreach","object_method","global_function","branch_function","list_foreach","string_foreach_utf8_8192","dict_key_membership","dict_keys_contains","list_contains","or_condition"}
required.update(name for name, *_ in cases if name.startswith("string_index_"))
with tempfile.TemporaryDirectory() as work:
    path=Path(work)/"audit.lmno"
    for name, setup, body, result, expected, n in cases:
        source=f'''addm //lumlan, time, rescon//
#[lumlan, time, rescon]#.init()
{setup}
var vmStart:(int)=rescon.vm_loops()
var genericStart:(int)=rescon.lvm_generic_loops()
var callsStart:(int)=rescon.lvm_fast_calls()
var start:(float)=time.start()
{body}
var elapsed:(float)=time.end(start)
assert({result}=={expected})
lumlan.cprint(elapsed,"|",rescon.vm_loops()-vmStart,"|",rescon.lvm_generic_loops()-genericStart,"|",rescon.lvm_fast_calls()-callsStart,"\\n")
'''
        path.write_text(source,encoding="utf-8")
        try:
            rows=[]
            for _ in range(3):
                run=subprocess.run([str(exe),str(path)],capture_output=True,encoding="utf-8",errors="replace",env=env,timeout=30)
                if run.returncode: raise RuntimeError(run.stdout+" "+run.stderr)
                m=re.search(r"^([0-9.eE+-]+)\|(\d+)\|(\d+)\|(\d+)\s*$",run.stdout,re.M)
                if not m: raise RuntimeError("unexpected output "+run.stdout)
                rows.append((float(m[1]),int(m[2]),int(m[3]),int(m[4])))
            if "--require-optimized" in sys.argv and name in required and any(r[1]!=1 or r[2]!=0 for r in rows):
                raise RuntimeError(f"typed specialization missing: {rows}")
            secs=statistics.median(r[0] for r in rows)
            print("AUDIT "+json.dumps(dict(name=name,iterations=n,median_s=secs,ns_per_op=secs*1e9/n,optimized=rows[0][1],generic=rows[0][2],fast_calls=rows[0][3])),flush=True)
        except Exception as e:
            failed+=1
            print("AUDIT_ERROR "+json.dumps(dict(name=name,error=str(e))),flush=True)
print(f"AUDIT_COMPLETE {len(cases)-failed}/{len(cases)}",flush=True)
sys.exit(1 if failed else 0)

