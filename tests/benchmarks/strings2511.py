"""String parity + same-machine before/after benchmarks (seconds, median)."""
import argparse
import json
import os
from pathlib import Path
import re
import statistics
import subprocess
import tempfile

HEADER = 'addm //lumlan, time, rescon//\n#[lumlan, time, rescon]#.init()\n'
CASES = {
    "mixed_interpolation": (r'''
var result:(string)=""
var f:(float)=1.25
var b:(bool)=TRUE
var name:(string)="é🙂"
for(i:(int)=0,i<3,i++):{
    result="\f{name}|\f{i-5}|\f{f}|\f{b}"
    f+=0.25
    b=NOT b
}
assert(result=="é🙂|-3|1.75|TRUE")
assert(name=="é🙂" AND result.len()==15)
''', True),
    "big_integer_overflow": (r'''
var x:(int)=9223372036854775806
var result:(string)=""
for(i:(int)=0,i<3,i++):{
    x++
    result="\f{x}"
}
assert(result=="9223372036854775809")
assert(x==9223372036854775809)
var y:(int)=-9223372036854775808
for(i:(int)=0,i<2,i++):{
    result="\f{y}"
}
assert(result=="-9223372036854775808")
''', True),
    "unicode_cache_and_index": (r'''
var s:(string)=""
var score:(int)=0
var c:(string)=""
for(i:(int)=0,i<3,i++):{
    s="汉🙂\f{i}"
    score+=s.len()
    c=s[1]
    s+="é"
    score+=s.len()
}
assert(score==21 AND c=="🙂" AND s=="汉🙂2é")
assert("".len()==0 AND "é".len()==2)
''', True),
    "local_slot_isolation": (r'''
var outer:(string)="original"
var result:(string)=""
for(i:(int)=0,i<3,i++):{
    var t:(string)="\f{i}"
    var q:(string)=t
    t+="!"
    result+=q+t
}
assert(result=="00!11!22!")
assert(outer=="original")
''', True),
    "append_alias_and_dictionary": (r'''
var a:(string)="prefix"
var b:(string)=a
list l=[a]
dict d={"prefix":7}
a+="x"
assert(b=="prefix" AND l[0]=="prefix" AND d[b]==7)
a+=a
assert(a=="prefixxprefixx")
var k:(string)="prefix"
dict d2={}
d2.add(k,9)
k+="other"
assert(d2["prefix"]==9)
''', False),
    "generic_format_functions": (r'''
lumlan.defin("format",(x:(int),y:(float),b:(bool)),return:(string)):{
    return "a\f{x+1}/\f{y*2.0}/\f{b}"
}
assert(function("format",(9223372036854775807,1.25,TRUE))=="a9223372036854775808/2.5/TRUE")
assert(function("format",(-3,-0.5,FALSE))=="a-2/-1.0/FALSE")
var x:(int)=0
lumlan.defin("next",(),return:(int)):{x++ return x}
var s:(string)='\f{function("next",())}/\f{function("next",())}'
assert(s=="1/2" AND x==2)
''', False),
    "comparison_invalidation": (r'''
var s:(string)=""
var count:(int)=0
for(i:(int)=0,i<5,i++):{
    s="\f{i}"
    if(s=="2"):{count++}
}
assert(count==1 AND s=="4")
''', True),
    "error_commit": (r'''
var x:(int)=0
var result:(string)="safe"
var caught:(bool)=FALSE
try:{
    for(i:(int)=0,i<4,i++):{
        x++
        result="\f{12/%(2-i)}"
    }
}except():{caught=TRUE}
assert(caught AND x==3 AND result=="12")
''', False),
}
N = 200_000
BENCH = {
    "original_format_len": (
        "var sl:(int)=0",
        rf'for(i:(int)=0,i<{N},i++):{{var st:(string)="lumino\f{{i%1000}}" sl+=st.len()}}',
        f"assert(sl=={sum(len('lumino'+str(i%1000)) for i in range(N))})"),
    "unicode_format_len": (
        "var sl:(int)=0",
        rf'for(i:(int)=0,i<{N},i++):{{var st:(string)="é漢🙂\f{{i%1000}}" sl+=st.len()}}',
        f"assert(sl=={sum(len('é漢🙂'+str(i%1000)) for i in range(N))})"),
    "append_growth": (
        'var s:(string)=""',
        f'for(i:(int)=0,i<{N},i++):{{s+="ab"}}',
        f'assert(s.len()=={N*2} AND s[0]=="a" AND s[-1]=="b")'),
    "format_function": (
        r'''lumlan.defin("label",(x:(int)),return:(string)):{return "item-\f{(x*3)%1000}"} 
var sl:(int)=0''',
        f'for(i:(int)=0,i<{N},i++):{{var st:(string)=function("label",(i,)) sl+=st.len()}}',
        f"assert(sl=={sum(len('item-'+str((i*3)%1000)) for i in range(N))})"),
    "unicode_length": (
        'var s:(string)="é漢🙂"*2048\nvar sl:(int)=0',
        'for(i:(int)=0,i<20000,i++):{sl+=s.len()}',
        'assert(sl==122880000)'),
}

def run(exe, path, source, mode):
    path.write_text(HEADER+source, encoding="utf-8")
    env=dict(os.environ,LUMINO_VM=str(mode),LUMINO_CLVS="1")
    r=subprocess.run([str(exe),str(path)],cwd=path.parent,env=env,capture_output=True,encoding="utf-8",timeout=120)
    if r.returncode:
        raise RuntimeError(f"{path.stem} LVM={mode}: {r.returncode} {r.stdout} {r.stderr}")
    return r.stdout

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("candidate",type=Path)
    parser.add_argument("--baseline",type=Path)
    parser.add_argument("--samples",type=int,default=5)
    args=parser.parse_args()
    candidate=args.candidate.resolve()
    candidate_version=subprocess.check_output([str(candidate),"--version"],encoding="utf8").split()[1]
    versions=[(candidate_version,candidate)]
    if args.baseline:versions.insert(0,("2.5.10",args.baseline.resolve()))
    for label,exe in versions:
        version=subprocess.check_output([str(exe),"--version"],encoding="utf8").strip()
        assert version.startswith("Lumino "+label+" "),version
        print("STR_VERSION "+version,flush=True)
    with tempfile.TemporaryDirectory() as tmp:
        path=Path(tmp)/"test.lmno"
        for label,(case,typed) in CASES.items():
            for mode in (0,1):
                output=run(candidate,path,case+'\nlumlan.cprint("LOOPS ",rescon.vm_loops()," ",rescon.lvm_generic_loops(),"\\n")\n',mode)
                match=re.search(r"LOOPS (\d+) (\d+)",output)
                assert match,(label,output)
                opt,generic=map(int,match.groups())
                if mode==1 and typed:assert opt>0 and generic==0,(label,opt,generic)
                if mode==0:assert opt==0,(label,opt,generic)
                print("STR_PASS "+json.dumps(dict(name=label,vm=mode,optimized=opt,generic=generic)),flush=True)
        for label,(setup,body,check) in BENCH.items():
            program=setup+'\nvar start:(float)=time.start()\n'+body+'\nvar elapsed:(float)=time.end(start)\n'+check+'\nlumlan.cprint("RESULT ",elapsed," ",rescon.vm_loops()," ",rescon.lvm_generic_loops(),"\\n")\n'
            for mode in (0,1):
                samples={v:[] for v,_ in versions};counters={}
                for j in range(args.samples):
                    order=versions if j%2==0 else list(reversed(versions))
                    for v,exe in order:
                        output=run(exe,path,program,mode)
                        match=re.search(r"RESULT ([0-9.eE+-]+) (\d+) (\d+)",output)
                        assert match,(label,output)
                        t,opt,generic=match.groups()
                        samples[v].append(float(t));counters[v]=[int(opt),int(generic)]
                med={v:statistics.median(values) for v,values in samples.items()}
                if mode==1 and label in ("original_format_len","unicode_format_len","append_growth","unicode_length"):
                    assert counters[candidate_version][0]>0 and counters[candidate_version][1]==0,(label,counters)
                print("STR_BENCH "+json.dumps(dict(name=label,vm=mode,median_s=med,loops=counters,samples=samples)),flush=True)
    print("STR_COMPLETE",flush=True)
if __name__=="__main__":main()
