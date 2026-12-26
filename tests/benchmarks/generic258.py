"""Measure and verify dynamic bytecode only (LUMINO_VM=0)."""
import argparse, json, os, re, statistics, subprocess, tempfile
from pathlib import Path

HEAD = 'addm //lumlan, time, rescon, math//\n#[lumlan, time, rescon, math]#.init()\n'
CASES = {
    "integer_alias": '''
var x:(int)=99
var y:(int)=x
list a=[x]
dict d={"x":x}
x++
assert(x==100 AND y==99 AND a[0]==99 AND d["x"]==99)
x+=x
assert(x==200 AND y==99)
''',
    "float_alias": '''
var x:(float)=1.25
var y:(float)=x
list a=[x]
x+=2
assert(x==3.25 AND y==1.25 AND a[0]==1.25)
x*=x
assert(x==10.5625)
''',
    "constant_failure": '''
var constval:(const,int)=3
var caught:(bool)=FALSE
try:{constval++}except():{caught=TRUE}
assert(caught AND constval==3)
''',
    "dynamic_type_changes": '''
var a:(any)=1
a+=2
a+=0.5
assert(a==3.5 AND a.type()=="float")
a="a"
a+="b"
assert(a=="ab")
a=[1,2]
a+=[3]
assert(a==[1,2,3])
''',
    "overflow": '''
var a:(int)=9223372036854775807
a++
assert(a==9223372036854775808)
a*=2
assert(a==18446744073709551616)
a-=18446744073709551617
assert(a==-1)
var b:(int)=-9223372036854775808
b--
assert(b==-9223372036854775809)
''',
    "signed_modulo": '''
var a:(int)=-9
var b:(int)=4
assert(a%b==3 AND a/%b==-3)
a%=b
assert(a==3)
assert(9%-4==-3 AND 9/%-4==-3)
''',
    "numeric_comparisons": '''
var a:(int)=9007199254740993
var b:(float)=9007199254740992.0
assert(a>b AND b<a AND a!=b)
assert(a-1==b)
assert(-2<-1.5 AND 2.5>2)
assert(1==1.0 AND FALSE!=TRUE)
assert("abc"<"abd")
''',
    "float_special_values": '''
var a:(float)=1e308
a*=2.0
var caught:(bool)=FALSE
try:{if(a>0.0):{pass}}except():{caught=TRUE}
assert(caught)
var b:(float)=1.0
caught=FALSE
try:{b/=0.0}catch():{caught=TRUE}
assert(caught AND b==1.0)
'''.replace("catch():","except():"),
    "scope_and_closure": '''
var x:(int)=3
list f=[]
if(TRUE):{
    var x:(int)=9
    f.append(lambda():x)
}
assert(x==3 AND f[0]()==9)
if(TRUE):{x++}
assert(x==4)
''',
    "foreach_snapshot": '''
list a:(int)=[1,2,3,4]
var total:(int)=0
for(n:(int) in a):{
    a[0]=99
    total+=n
}
assert(total==10 AND a[0]==99)
''',
    "foreach_tuple": '''
tuple a:(int)=(1,2,3,4)
var total:(int)=0
for(n:(int) in a):{total+=n}
assert(total==10)
''',
    "foreach_binding_alias": '''
list a:(int)=[1,2,3]
list saved=[]
for(x:(int) in a):{saved.append(x) x++}
assert(saved==[1,2,3])
''',
    "foreach_closure": '''
list a:(int)=[1,2,3]
list saved=[]
for(x:(int) in a):{saved.append(lambda():x)}
assert(saved[0]()==1 AND saved[1]()==2 AND saved[2]()==3)
''',
    "control_flow": '''
var x:(int)=0
var total:(int)=0
while(x<10):{
    x++
    if(x==2):{continue}
    if(x==5):{break}
    total+=x
}
assert(x==5 AND total==8)
''',
    "deep_stack": '''
var a:(int)=1
var b:(int)=2
var c:(int)=3
var d:(int)=4
var e:(int)=5
var f:(int)=6
var g:(int)=7
var h:(int)=8
var i:(int)=9
var j:(int)=10
assert(a+(b+(c+(d+(e+(f+(g+(h+(i+j))))))))==55)
list values=[a,b,c,d,e,f,g,h,i,j]
assert(values.len()==10 AND values[9]==10)
''',
    "named_and_local_calls": '''
lumlan.defin("sum",(x:(int),y:(int)),return:(int)):{return x+y}
lumlan.defin("countdown",(n:(int)),return:(int)):{
    if(n==0):{return 0}
    return function("countdown",(n-1,))+1
}
assert(function("sum",(3,4))==7)
assert(function("countdown",(100,))==100)
''',
    "short_circuit": '''
var x:(int)=0
lumlan.defin("effect",(),return:(bool)):{x++ return TRUE}
if(FALSE AND function("effect",())):{pass}
if(TRUE OR function("effect",())):{pass}
assert(x==0)
if(TRUE AND function("effect",())):{pass}
assert(x==1)
''',
}
N=200000
def recurrence(n):
    x=1
    for i in range(n):
        x=(x*17+i)%1000003
    return x
def branch(n):
    x=0
    for i in range(n):
        x+=i
        if x>1000000:x=2000000-x
    return x
def float_recurrence(n):
    x=.5
    for i in range(n):x=x*.99999+(i%97)*.00001
    return x
BENCH = {
    "while_int": ("var x:(int)=0",f"while(x<{N}):{{x++}}",f"assert(x=={N})"),
    "for_int": ("var x:(int)=0",f"for(i:(int)=0,i<{N},i++):{{x+=i}}",f"assert(x=={N*(N-1)//2})"),
    "branch": ("var x:(int)=0",f"for(i:(int)=0,i<{N},i++):{{x+=i if(x>1000000):{{x=2000000-x}}}}",f"assert(x=={branch(N)})"),
    "any_recurrence": ("var x:(any)=1",f"for(i:(int)=0,i<{N},i++):{{x=(x*17+i)%1000003}}",f"assert(x=={recurrence(N)})"),
    "float_recurrence": ("var x:(float)=0.5",f"for(i:(int)=0,i<{N},i++):{{x=x*0.99999+(i%97)*0.00001}}",f"assert(math.fabs(x-{float_recurrence(N):.17g})<0.000000001)"),
    "function": ('lumlan.defin("step",(x:(int),i:(int)),return:(int)):{return (x*17+i)%1000003}\nvar x:(int)=1',f'for(i:(int)=0,i<{N},i++):{{x=function("step",(x,i))}}',f"assert(x=={recurrence(N)})"),
    "packed_foreach": (f"list a:(int)=[]\nfor(i:(int)=0,i<{N},i++):{{a.append(i)}}\nvar x:(int)=0", "for(v:(int) in a):{x+=v}",f"assert(x=={N*(N-1)//2})"),
    "dict_index": ('dict d={1:2,2:4,3:6,4:8}\nvar x:(int)=0',f"for(i:(int)=0,i<{N},i++):{{x+=d[i%4+1]}}",f"assert(x=={N*5})"),
    "string_format": ('var x:(int)=0',f'for(i:(int)=0,i<{N},i++):{{var st:(string)="lumino\\f{{i%1000}}" x+=st.len()}}',f"assert(x=={sum(len('lumino'+str(i%1000)) for i in range(N))})"),
}
def run(exe, name, source, root, clvs="1", vm="0"):
    path=root/(name+".lmno");path.write_text(HEAD+source,encoding="utf-8")
    r=subprocess.run([str(exe),str(path)],cwd=root,env=dict(os.environ,LUMINO_VM=vm,LUMINO_CLVS=clvs),capture_output=True,text=True,timeout=60)
    if r.returncode:raise RuntimeError(f"{exe} {name} VM={vm} CLVS={clvs}: {r.stdout} {r.stderr}")
    return r.stdout
def main():
    parser=argparse.ArgumentParser();parser.add_argument("candidate",type=Path);parser.add_argument("--baseline",type=Path);parser.add_argument("--samples",type=int,default=5)
    args=parser.parse_args();candidate=args.candidate.resolve()
    with tempfile.TemporaryDirectory() as tmp:
        root=Path(tmp)
        for name,src in CASES.items():
            for vm,clvs in (("0","1"),("0","0"),("1","1")):
                run(candidate,name,src,root,clvs,vm)
            print("GENERIC_PASS",name,flush=True)
        for name,(setup,body,verify) in BENCH.items():
            src=setup+'''
var b_opt:(int)=rescon.vm_loops()
var b_gen:(int)=rescon.lvm_generic_loops()
var start:(float)=time.start()
'''+body+'''
var elapsed:(float)=time.end(start)
'''+verify+'''
lumlan.cprint("BENCH ",elapsed," ",rescon.vm_loops()-b_opt," ",rescon.lvm_generic_loops()-b_gen,"\\n")
'''
            records={}
            versions=[("2.5.7",args.baseline),("2.5.8",candidate)]
            versions=[(label,exe.resolve()) for label,exe in versions if exe is not None]
            samples={label:[] for label,_ in versions}
            for repeat in range(args.samples):
                for label,exe in (versions if repeat%2==0 else list(reversed(versions))):
                    out=run(exe,name,src,root)
                    m=re.search(r"BENCH ([\d.eE+-]+) (\d+) (\d+)",out)
                    assert m,(name,out)
                    assert int(m[2])==0 and int(m[3])>=1,(name,out)
                    samples[label].append(float(m[1]))
                    records[label]={"median_s":statistics.median(samples[label]),"optimized":int(m[2]),"generic":int(m[3]),"samples_s":samples[label]}
            print("GENERIC_RESULT",json.dumps({"name":name,**records}),flush=True)
        print("GENERIC_COMPLETE",flush=True)
if __name__=="__main__":main()
