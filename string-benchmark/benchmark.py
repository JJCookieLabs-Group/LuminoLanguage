"""Lumino 2.5.12/2.5.13 independent feature suite, Linux RSS and internal timing."""
import argparse, csv, json, math, os, pathlib, selectors, statistics, subprocess, tempfile, time
N=200000
S=N*(N-1)//2
cases=[]
def loop(body,n=N):return f'for(i:(int)=0,i<{n},i++):{{{body}}}'
def add(category,name,setup,body,check,n=N):
    cases.append(dict(category=category,name=name,setup=setup,body=body,check=check,operations=n))
def eq(category,name,setup,body,expr,expected,n=N):
    add(category,name,setup,body,f'assert({expr}=={expected})',n)
def recurrence(n):
    x=1
    for i in range(n):x=(x*17+i)%1000003
    return x
def fr(n):
    x=.5
    for i in range(n):x=x*.99999+(i%97)*.00001
    return x
# Scalar arithmetic, exact integers, floating point, booleans and conversions.
eq("Numerique","int_sum","var x:(int)=0",loop("x+=i"),"x",S)
eq("Numerique","int_recurrence","var x:(int)=1",loop("x=(x*17+i)%1000003"),"x",recurrence(N))
eq("Numerique","any_recurrence","var x:(any)=1",loop("x=(x*17+i)%1000003"),"x",recurrence(N))
add("Numerique","float_recurrence","addm //math//\nmath.init()\nvar x:(float)=0.5",loop("x=x*0.99999+(i%97)*0.00001"),f"assert(math.fabs(x-{fr(N):.17g})<0.000000001)")
eq("Numerique","bigint_256","var x:(int)=2**255",loop("x+=i",40000),"x",2**255+40000*39999//2,40000)
eq("Numerique","bitwise","var x:(int)=0",loop("x+=((i BAND 255) BOR 256)"),"x",sum((i&255)|256 for i in range(N)))
eq("Numerique","signed_modulo","var x:(int)=0",loop("x+=(-i)%97"),"x",sum((-i)%97 for i in range(N)))
eq("Numerique","int_float_compare","var x:(int)=0\nvar a:(int)=9007199254740993\nvar b:(float)=9007199254740992.0",loop("if(a>b):{x++}"),"x",N)
eq("Numerique","complex_add","var x:(complex)=complex(0,0)",loop("x+=complex(1,2)",20000),"x","complex(20000,40000)",20000)
eq("Numerique","conversion","var x:(int)=0\nvar s:(string)=\"12345\"",loop("x+=s.int",40000),"x",12345*40000,40000)
# Control flow.
eq("Controle","while","var x:(int)=0","while(x<200000):{x++}","x",N)
eq("Controle","while_break","var x:(int)=0","while(TRUE):{x++ if(x==200000):{break}}","x",N)
eq("Controle","while_continue","var i:(int)=0\nvar x:(int)=0","while(i<200000):{i++ if(i%2==0):{continue} x++}","x",N//2)
eq("Controle","if_or","var x:(int)=0",loop("if(i<50000 OR i>=150000):{x+=i}"),"x",sum(i for i in range(N) if i<50000 or i>=150000))
eq("Controle","nested_loops","var x:(int)=0",loop("for(j:(int)=0,j<100,j++):{x+=j}",2000),"x",2000*4950)
eq("Controle","exceptions","var x:(int)=0",loop('try:{raise("test")}except():{x++}finally:{x++}',10000),"x",20000,10000)
eq("Controle","switch","var x:(int)=0",loop("switch(i%3):{case(0):{x+=1} case(1):{x+=2} default:{x+=3}}",30000),"x",60000,30000)
# Strings.
eq("Chaines","ascii_format","var x:(int)=0",loop(r'var s:(string)="lumino\f{i%1000}" x+=s.len()'),"x",sum(len("lumino"+str(i%1000)) for i in range(N)))
eq("Chaines","unicode_format","var x:(int)=0",loop(r'var s:(string)="é漢🙂\f{i%1000}" x+=s.len()'),"x",sum(len("é漢🙂"+str(i%1000)) for i in range(N)))
eq("Chaines","append_growth",'var s:(string)=""',loop('s+="ab"'),"s.len()",2*N)
eq("Chaines","ascii_index",'var s:(string)="abc"*2048\nvar x:(int)=0',loop('if(s[(i%2048)*3]=="a"):{x++}',4000),"x",4000,4000)
eq("Chaines","unicode_index",'var s:(string)="é漢🙂"*2048\nvar x:(int)=0',loop('if(s[(i%2048)*3+2]=="🙂"):{x++}',4000),"x",4000,4000)
eq("Chaines","unicode_length",'var s:(string)="é漢🙂"*2048\nvar x:(int)=0',loop("x+=s.len()",20000),"x",122880000,20000)
eq("Chaines","unicode_slice",'var s:(string)="é漢🙂"*2048\nvar x:(int)=0',loop('var y:(string)=s[3:9] x+=y.len()',10000),"x",60000,10000)
eq("Chaines","smanip_upper",'addm //smanip//\nsmanip.init()\nvar s:(string)="hello world"\nvar x:(int)=0',loop('if(s.smanip.upper()=="HELLO WORLD"):{x++}',40000),"x",40000,40000)
# Lists (regular, irregular, wide, mixed), snapshots and other collections.
eq("Listes","append_regular","list a:(int)=[]",loop("a.append(i)"),"a.len()",N)
eq("Listes","append_irregular","list a:(int)=[]",loop("a.append((i*17)%1000003)"),"a.len()",N)
eq("Listes","append_int64","list a:(int)=[]",loop("a.append(4294967296+(i*17)%1000003)"),"a.len()",N)
eq("Listes","append_bigint","list a:(int)=[]",loop("a.append(2**100+i)",40000),"a.len()",40000,40000)
eq("Listes","append_mixed","list a:(any)=[]",loop("if(i%2==0):{a.append(i)}else():{a.append(0.5)}",50000),"a.len()",50000,50000)
base="list a:(int)=[]\n"+loop("a.append(i)")+"\nvar x:(int)=0"
irrbase="list a:(int)=[]\n"+loop("a.append((i*17)%1000003)")+"\nvar x:(int)=0"
eq("Listes","index_regular",base,loop("x+=a[i]"),"x",S)
eq("Listes","index_irregular",irrbase,loop("x+=a[i]"),"x",sum((i*17)%1000003 for i in range(N)))
eq("Listes","foreach_regular",base,"for(v:(int) in a):{x+=v}","x",S)
eq("Listes","foreach_irregular",irrbase,"for(v:(int) in a):{x+=v}","x",sum((i*17)%1000003 for i in range(N)))
eq("Listes","copy_mutation",base,"var b:(any)=a.copy()\nb[0]=42\nx=a[0]+b[0]+b[-1]","x",42+N-1,1)
eq("Listes","list_sort","list a:(int)=[]\n"+loop("a.append((i*17)%1000003)"),"a.sort()","a[0]",0,N)
eq("Listes","list_slice",base,loop("var b:(any)=a[100:164] x+=b.len()",1000),"x",64000,1000)
eq("Collections","tuple_index","tuple a:(int)=(1,3,7,9)\nvar x:(int)=0",loop("x+=a[i%4]"),"x",N*5)
eq("Collections","dict_build","dict d={}",loop("d[i]=i*2"),"d.len()",N)
eq("Collections","dict_index","dict d={}\n"+loop("d[i]=i*2",10000)+"\nvar x:(int)=0",loop("x+=d[i%10000]"),"x",sum(2*(i%10000) for i in range(N)))
eq("Collections","dict_string_keys","dict d={}\nvar x:(int)=0",loop(r'var k:(string)="key\f{i}" d[k]=i',20000),"d.len()",20000,20000)
eq("Collections","set_build","set a:(int)",loop("a.add(i)"),"a.len()",N)
eq("Collections","set_membership","set a:(int)\n"+loop("a.add(i)",1024)+"\nvar x:(int)=0",loop("if(i%2048 in a):{x++}"),"x",sum(i%2048<1024 for i in range(N)))
eq("Collections","bytes_index","var a:(bytes)=bytes([1,2,3,4])\nvar x:(int)=0",loop("x+=a[i%4]"),"x",N*5//2)
# Functions, closures and objects.
eq("Fonctions","pure_call",'lumlan.defin("step",(x:(int),i:(int)),return:(int)):{return (x*17+i)%1000003}\nvar x:(int)=1',loop('x=function("step",(x,i))'),"x",recurrence(N))
eq("Fonctions","capture_call",'var delta:(int)=1\nlumlan.defin("step",(x:(int)),return:(int)):{return x+delta}\nvar x:(int)=0',loop('x=function("step",(x,))'),"x",N)
eq("Fonctions","branch_call",'lumlan.defin("step",(x:(int)),return:(int)):{if(x%2==0):{return x+1}else():{return x+2}}\nvar x:(int)=0',loop('x=function("step",(x,))'),"x",2*N-1)
eq("Fonctions","recursive_call",'lumlan.defin("down",(n:(int)),return:(int)):{if(n==0):{return 0} return function("down",(n-1,))+1}\nvar x:(int)=0',loop('x+=function("down",(30,))',5000),"x",150000,150000)
eq("Fonctions","lambda_call","var f:(any)=lambda(x):x+1\nvar x:(int)=0",loop("x=f(x)",40000),"x",40000,40000)
eq("Objets","object_method",'lumlan.class(name:(string)="Counter"):{var value:(int)=0 lumlan.defin("inc",(),VOID):{self.value++}}\nvar obj:(Counter)=Counter()',loop("obj.inc()"),"obj.value",N)
eq("Objets","object_create",'lumlan.class(name:(string)="Counter"):{var value:(int)=7}\nvar x:(int)=0',loop("var obj:(Counter)=Counter() x+=obj.value",20000),"x",140000,20000)
eq("Objets","enum","enum Color:{red,green,blue}\nvar x:(int)=0",loop("if(Color.green!=Color.red):{x++}",40000),"x",40000,40000)
# Standard modules, isolated I/O and selective imports.
eq("Modules","math_sqrt","addm //math//\nmath.init()\nvar x:(float)=0.0",loop("x+=math.sqrt(81.0)"),"x",9*N)
add("Modules","random_seed","addm //random//\nrandom.init()\nrandom.seed(123)\nvar x:(int)=0",loop("x+=random.randint(1,6)",40000),"assert(x>=40000 AND x<=240000)",40000)
eq("Modules","json_value",'var s:(string)=\'{"x":42,"y":[1,2,3]}\'\nvar x:(int)=0',loop('var d:(any)=s.value() x+=d["x"]',10000),"x",420000,10000)
eq("Modules","file_io",'addm //filemgr//\nfilemgr.init()\nvar s:(string)="abc"*1000\nvar x:(int)=0',loop('filemgr.write("bench.txt",s) var b:(string)=filemgr.read("bench.txt") x+=b.len()',1000),"x",3000000,1000)
eq("Modules","os_pid","addm //OS//\nOS.init()\nvar x:(int)=0",loop("if(OS.pid()>0):{x++}",20000),"x",20000,20000)
eq("Modules","from_load","from //fixture// load {twice}\nvar x:(int)=0",loop("x+=twice(i)",40000),"x",40000*39999,40000)
eq("Modules","time_calls","var x:(int)=0",loop("if(time.start()>0.0):{x++}",20000),"x",20000,20000)
eq("Modules","rescon_memory","var x:(int)=0",loop("if(rescon.memory()>0):{x++}",2000),"x",2000,2000)

HEADER='addm //lumlan, time, rescon//\n#[lumlan, time, rescon]#.init()\n'
def source(c):
    return HEADER+c["setup"]+'\nlumlan.cprint("READY\\n")\nvar gate:(int)\nlumlan.cscan(gate)\nvar opt0:(int)=rescon.vm_loops()\nvar gen0:(int)=rescon.lvm_generic_loops()\nvar t0:(float)=time.start()\n'+c["body"]+'\nvar duration:(float)=time.end(t0)\n'+c["check"]+'\nlumlan.cprint("RESULT ",duration," ",rescon.vm_loops()-opt0," ",rescon.lvm_generic_loops()-gen0,"\\n")\nlumlan.cscan(gate)\nlumlan.cprint("DONE\\n")\n'
def line(p,timeout=90):
    with selectors.DefaultSelector() as sel:
        sel.register(p.stdout,selectors.EVENT_READ)
        if not sel.select(timeout):raise TimeoutError("timeout waiting for output")
    s=p.stdout.readline().strip()
    if not s:raise RuntimeError("ended: "+p.stderr.read()[:1000])
    return s
def mem(pid):
    time.sleep(.005)
    r={}
    for l in pathlib.Path(f"/proc/{pid}/smaps_rollup").read_text().splitlines():
        if l.startswith(("Rss:","Pss:")):r[l.split(":")[0].lower()]=int(l.split()[1])*1024
    for l in pathlib.Path(f"/proc/{pid}/status").read_text().splitlines():
        if l.startswith("VmHWM:"):r["peak"]=int(l.split()[1])*1024
    r["peak"]=max(r["rss"],r.get("peak",0))
    return r
def trial(exe,mode,path):
    start=time.perf_counter()
    p=subprocess.Popen([str(exe),str(path)],cwd=path.parent,env=dict(os.environ,LUMINO_VM=str(mode),LUMINO_CLVS="1"),stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,bufsize=1)
    try:
        if line(p)!="READY":raise RuntimeError("bad READY")
        startup=time.perf_counter()-start
        base=mem(p.pid)
        p.stdin.write("1\n");p.stdin.flush()
        result=line(p).split()
        if len(result)!=4 or result[0]!="RESULT":raise RuntimeError("bad RESULT "+str(result))
        t=float(result[1]);opt=int(result[2]);gen=int(result[3])
        if not math.isfinite(t) or t<0 or (mode==0 and opt):raise RuntimeError("bad timer/loop counters")
        loaded=mem(p.pid)
        p.stdin.write("1\n");p.stdin.flush()
        out,err=p.communicate(timeout=10)
        if p.returncode or out.strip()!="DONE":raise RuntimeError(f"exit {p.returncode}: {out} {err}")
        return dict(seconds=t,startup=startup,base=base["rss"],rss=loaded["rss"],peak=max(base["peak"],loaded["peak"]),pss=loaded["pss"],opt=opt,generic=gen)
    finally:
        if p.poll() is None:p.kill();p.wait()
def summarize(c,ver,mode,rows):
    return dict(category=c["category"],name=c["name"],operations=c["operations"],version=ver,mode=mode,**{k:statistics.median(r[k] for r in rows) for k in rows[0]},samples=rows)
def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("baseline",type=pathlib.Path);ap.add_argument("candidate",type=pathlib.Path)
    ap.add_argument("--samples",type=int,default=5);ap.add_argument("--output",type=pathlib.Path,default=pathlib.Path("feature-results.json"))
    ap.add_argument("--only",nargs="*");ap.add_argument("--category");args=ap.parse_args()
    pairs=[("2.5.12",args.baseline.resolve()),("2.5.13",args.candidate.resolve())]
    for v,e in pairs:
        actual=subprocess.check_output([str(e),"--version"],text=True).strip()
        assert actual.startswith("Lumino "+v+" "),actual
        print("VERSION "+actual,flush=True)
    results=[];errors=[]
    selected=[c for c in cases if (not args.only or c["name"] in args.only) and (not args.category or c["category"]==args.category)]
    print("SUITE "+json.dumps(dict(cases=len(selected),samples=args.samples)),flush=True)
    with tempfile.TemporaryDirectory() as tmp:
        root=pathlib.Path(tmp)
        (root/"fixture.lmno").write_text('addm //lumlan//\nlumlan.init()\nlumlan.defin("twice",(x:(int)),return:(int)):{return x*2}\n')
        for c in selected:
            path=root/(c["name"]+".lmno");path.write_text(source(c),encoding="utf-8")
            for mode in (1,0):
                rows={v:[] for v,e in pairs};failed=set()
                for repeat in range(args.samples):
                    for v,e in (pairs if repeat%2==0 else pairs[::-1]):
                        if v in failed:continue
                        try:rows[v].append(trial(e,mode,path))
                        except Exception as exc:
                            error=dict(category=c["category"],name=c["name"],version=v,mode=mode,error=str(exc));errors.append(error);failed.add(v);print("ERROR "+json.dumps(error),flush=True)
                for v,e in pairs:
                    if v in failed:continue
                    r=summarize(c,v,mode,rows[v]);results.append(r)
                    print("FEATURE "+json.dumps({k:x for k,x in r.items() if k!="samples"}),flush=True)
    args.output.write_text(json.dumps(dict(results=results,errors=errors),indent=2))
    csvpath=args.output.with_suffix(".csv")
    with csvpath.open("w",newline="") as f:
        keys=["category","name","operations","version","mode","seconds","startup","base","rss","peak","pss","opt","generic"]
        w=csv.DictWriter(f,fieldnames=keys);w.writeheader()
        for r in results:w.writerow({k:r[k] for k in keys})
    print("COMPLETE "+json.dumps(dict(cases=len(selected),results=len(results),expected=len(selected)*4,errors=len(errors))),flush=True)
    if errors:raise SystemExit(1)
if __name__=="__main__":main()
