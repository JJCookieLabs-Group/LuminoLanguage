import pathlib, subprocess, sys, json, statistics, runpy, io, contextlib, time
root=pathlib.Path(__file__).resolve().parent
sys.path.insert(0,str(root))
saved=sys.argv[:]
sys.argv=[str(root/"compare_general.py"),"/missing","__NO_CASE__"]
with contextlib.redirect_stdout(io.StringIO()):
    ns=runpy.run_path(str(root/"compare_general.py"))
sys.argv=saved
from workloads import enhance
original=enhance("Lumino",next(c[3] for c in ns["cases"] if c[0]=="Lumino"))
base='''addm //lumlan, rescon, time//
#[lumlan, rescon, time]#.init()
list a:(int)=[]
var start:(float)=time.start()
for (var i:(int)=0,i<200000,i++):{
    a.append(i)
}
var appendTime:(float)=time.end(start)
var total:(int)=0
start=time.start()
for (n:(int) in a):{
    total+=n
}
var foreachTime:(float)=time.end(start)
lumlan.cprint("Append: ",appendTime,"\\n")
lumlan.cprint("Foreach: ",foreachTime,"\\n")
lumlan.cprint("Result: ",total,"\\n")
lumlan.cprint("Optimized: ",rescon.vm_loops(),"\\n")
lumlan.cprint("Generic: ",rescon.lvm_generic_loops(),"\\n")
'''
dynamic=base.replace("list a:(int)=[]","var count:(int)=0\nlumlan.cscan(count)\nlist a:(int)=[]").replace("i<200000","i<count")
shadow=dynamic.replace("var total:(int)=0","var total:(int)=0\nvar x:(int)=1").replace("n:(int) in a","x:(int) in a").replace("total+=n","total+=x")
instrumented=original.replace("addm //lumlan//\nlumlan.init()","addm //lumlan, rescon, time//\n#[lumlan, rescon, time]#.init()")
instrumented=instrumented.replace("list a:(int)=[]","var diag_start:(float)=time.start()\nvar opt_before:(int)=rescon.vm_loops()\nvar gen_before:(int)=rescon.lvm_generic_loops()\nlist a:(int)=[]")
instrumented=instrumented.replace("for(x:(int) in a):{total+=x}",'''var diag_append:(float)=time.end(diag_start)
diag_start=time.start()
for(x:(int) in a):{total+=x}
var diag_foreach:(float)=time.end(diag_start)
lumlan.cprint("Append: ",diag_append,"\\n")
lumlan.cprint("Foreach: ",diag_foreach,"\\n")
lumlan.cprint("Result: ",total,"\\n")
lumlan.cprint("Optimized: ",rescon.vm_loops()-opt_before,"\\n")
lumlan.cprint("Generic: ",rescon.lvm_generic_loops()-gen_before,"\\n")
''')
variants={"isolated_literal":base,"isolated_dynamic":dynamic,"dynamic_shadow":shadow,"full_instrumented":instrumented,"full_renamed":instrumented.replace("for(x:(int) in a):{total+=x}","for(item:(int) in a):{total+=item}")}
for label,exe in zip(("2.5.0","2.5.6"),sys.argv[1:]):
    exe=str(pathlib.Path(exe).resolve())
    print("VERSION",label,subprocess.check_output([exe,"--version"],text=True).strip(),flush=True)
    for name,src in variants.items():
        path=root/("diag_"+name+".lmno");path.write_text(src)
        rows=[]
        for _ in range(3):
            run=subprocess.run([exe,str(path)],input="200000\n1\n1\n1\n1\n1\n",text=True,capture_output=True,timeout=90)
            if run.returncode:
                print("DIAG_ERROR",json.dumps({"version":label,"case":name,"stderr":run.stderr,"stdout":run.stdout}),flush=True);break
            fields={}
            for line in run.stdout.splitlines():
                if ": " in line:
                    k,v=line.split(": ",1)
                    if k in ("Append","Foreach","Result","Optimized","Generic"): fields[k]=float(v)
            if fields.get("Result")!=19999900000 or len(fields)!=5:
                print("DIAG_ERROR",json.dumps({"version":label,"case":name,"stdout":run.stdout}),flush=True);break
            rows.append(fields)
        if len(rows)==3:
            print("DIAG_RESULT",json.dumps({"version":label,"case":name,**{k:statistics.median(r[k] for r in rows) for k in rows[0]}}),flush=True)
