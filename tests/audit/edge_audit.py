"""Lumino 2.5.4 edge case and differential audit (no external dependencies)."""
import os, sys, json, random, subprocess, tempfile, time
from pathlib import Path
from collections import Counter
EXE=Path(sys.argv[1]).resolve()
MODES={"typed":("1","1"),"generic":("0","1"),"typed_linear":("1","0"),"generic_linear":("0","0")}
CASES=[]
HEAD="addm //lumlan, math, smanip//\n#[lumlan, math, smanip]#.init()\n"
def case(name, cat, src, expected="OK", allow_error=False):
    CASES.append((name,cat,src,expected,allow_error))
def ok(name,cat,src):
    case(name,cat,src+'\nlumlan.cprint("OK\\n")')
def out(name,cat,src,expected=None):
    case(name,cat,src,expected)
# Correctness and engine parity.
case("nan_self_equality","float",'''var n:(float)=math.nan
var hits:(int)=0
for(i:(int)=0,i<3,i++):{if(n==n):{hits++}}
lumlan.cprint(hits,"\\n")''',"NCV comparing",True)
case("nan_alias_equality","float",'''var n:(float)=math.nan
var alias:(float)=n
var hits:(int)=0
for(i:(int)=0,i<3,i++):{if(n==alias):{hits++}}
lumlan.cprint(hits,"\\n")''',"NCV comparing",True)
case("nan_generated_equality","float",'''var x:(float)=0.0
var hits:(int)=0
for(i:(int)=0,i<4,i++):{x=math.sqrt(-1.0) if(x==x):{hits++}}
lumlan.cprint(hits,"\\n")''',"NCV comparing",True)
out("negative_zero_literal","float",'''var x:(float)=0.0
for(i:(int)=0,i<1,i++):{x=-0.0}
lumlan.cprint(math.copysign(1.0,x),"\\n")''',"-1.0")
out("negative_zero_variable","float",'''var x:(float)=0.0
var y:(float)=0.0
for(i:(int)=0,i<1,i++):{y=-x}
lumlan.cprint(math.copysign(1.0,y),"\\n")''',"-1.0")
case("nan_order","float",'''var x:(float)=math.nan
var hits:(int)=0
for(i:(int)=0,i<3,i++):{if(x<=0.0):{hits++} if(x>=0.0):{hits+=10}}
lumlan.cprint(hits,"\\n")''',"NCV comparing",True)
ok("infinity_arithmetic","float",'''var x:(float)=math.inf
for(i:(int)=0,i<4,i++):{x=x+1.0}
assert(math.isinf(x))
assert(math.isncv(x))
assert(math.copysign(1.0,x)==1.0)''')
ok("subnormal_underflow","float",'''var x:(float)=math.nextafter(0.0,1.0)
for(i:(int)=0,i<4,i++):{x=x/2.0}
assert(x==0.0)''')
ok("integer_promotion_demotion","integer",'''var x:(int)=9223372036854775807
for(i:(int)=0,i<4,i++):{x+=1 x-=2 x+=1}
assert(x==9223372036854775807)''')
ok("floor_min_overflow","integer",'''var x:(int)=-9223372036854775808
var y:(int)=-1
var q:(int)=0
var r:(int)=0
for(i:(int)=0,i<3,i++):{q=x/%y r=x%y}
assert(q==9223372036854775808 AND r==0)''')
ok("wide_negative_bitwise","integer",'''var x:(int)=-18446744073709551617
var y:(int)=0
for(i:(int)=0,i<2,i++):{y=x BAND 18446744073709551615}
assert(y==18446744073709551615)''')
ok("big_shift_and_power","integer",'''var a:(int)=1 LSHIFT 4096
assert(a==2**4096)
assert((a RSHIFT 4096)==1)
assert((-a RSHIFT 4096)==-1)''')
ok("nested_promotion_loop","integer",'''var x:(int)=9223372036854775807
for(i:(int)=0,i<3,i++):{for(j:(int)=0,j<5,j++):{x+=j}}
assert(x==9223372036854775837)''')
ok("exception_after_partial_commit","exception",'''var x:(int)=0
var q:(int)=0
var caught:(bool)=FALSE
try:{for(i:(int)=0,i<10,i++):{x++ q=100/%(3-i)}}except():{caught=TRUE}
assert(caught AND x==4 AND q==100)''')
ok("wide_dictionary_promotion","collection",'''dict d={0:1,5:4,2:7}
var n:(int)=9223372036854775807
for(i:(int)=0,i<3,i++):{n++ d[5]=n d[2]=d[2]+1}
assert(d[5]==9223372036854775810 AND d[2]==10)
assert(d.keys()==[0,5,2])''')
ok("wide_dictionary_new_key","collection",'''dict d={0:1,5:4}
var n:(int)=9223372036854775807
for(i:(int)=0,i<3,i++):{n++ d[n]=i}
assert(d[9223372036854775808]==0 AND d[9223372036854775810]==2)
assert(d.len()==5)''')
ok("packed_list_overflow_materialization","collection",'''list a:(int)=[9223372036854775807,5]
var b:(lst)=a
for(i:(int)=0,i<4,i++):{a[0]=a[0]+1 b[1]=b[1]+1}
assert(a[0]==9223372036854775811 AND b[1]==9)''')
ok("packed_set_wide","collection",'''set s:(int)={0,1}
var x:(int)=9223372036854775807
var hits:(int)=0
for(i:(int)=0,i<4,i++):{x++ s.add(x) if(x in s):{hits++}}
assert(s.len()==6 AND hits==4)''')
ok("packed_dict_mixed_string","collection",'''dict d={0:1,5:4}
var hits:(int)=0
for(i:(int)=0,i<4,i++):{d["x"]=i d[5]=d[5]+1 if(i in d):{hits++}}
assert(d["x"]==3 AND d[5]==8 AND hits==1)''')
ok("mutable_key_nested","collection",'''list key=[1,[2]]
dict d={}
d[key]=7
key[1].append(3)
assert(d[[1,[2]]]==7 AND NOT ([1,[2,3]] in d))
assert(d.len()==1)''')
ok("dict_copy_packed_isolation","collection",'''dict original={0:1,5:8}
var clone:(dct)=original.copy()
clone[5]=9
clone[1]=3
assert(original[5]==8 AND original.len()==2)
assert(clone[5]==9 AND clone.len()==3)''')
ok("list_deepcopy_nested","collection",'''list a=[[1],[2]]
var b:(lst)=a.deepCopy()
b[0].append(9)
assert(a[0]==[1] AND b[0]==[1,9])''')
ok("foreach_reverse_snapshot","collection",'''list a:(int)=[1,2,3,4]
var seen:(int)=0
for(x:(int) in a):{seen=seen*10+x a[0]=99}
assert(seen==1234 AND a[0]==99)''')
ok("foreach_shadow_outer","scope",'''list a:(int)=[1,2,3]
var x:(int)=42
var seen:(int)=0
for(x:(int) in a):{seen+=x}
assert(x==42 AND seen==6)''')
ok("tuple_wide_snapshot","collection",'''tuple a:(int)=(9223372036854775808,2,3)
var sum:(int)=0
for(x:(int) in a):{sum+=x}
assert(sum==9223372036854775813)''')
ok("empty_foreach_invalid_type","collection",'''list a:(int)=[]
var count:(int)=0
for(x:(string) in a):{count++}
assert(count==0)''')
ok("foreach_mixed_partial_error","collection",'''list a=[1,2,"bad",4]
var sum:(int)=0
var caught:(bool)=FALSE
try:{for(x:(int) in a):{sum+=x}}except():{caught=TRUE}
assert(sum==3 AND caught)''')
ok("any_type_flip","dynamic",'''var x:(any)=1
var tally:(int)=0
for(i:(int)=0,i<6,i++):{if(i%2==0):{x="abc"}else():{x=5} if(x==5):{tally++}}
assert(tally==3 AND x==5)''')
ok("any_speculative_rollback","dynamic",'''var x:(any)=9223372036854775806
var n:(int)=0
for(i:(int)=0,i<5,i++):{x++ n++}
assert(x==9223372036854775811 AND n==5)''')
ok("any_guard_error_no_double_write","dynamic",'''var x:(any)=0
list a=[0,"x",2]
var caught:(bool)=FALSE
try:{for(i:(int)=0,i<4,i++):{x++ a[i]=x}}except():{caught=TRUE}
assert(x==4 AND a==[1,2,3] AND caught)''')
ok("nested_finally_target","control",'''var x:(int)=0
var cleaned:(int)=0
while(TRUE):{x++ for(i:(int)=0,i<3,i++):{try:{break:<"while">}finally:{cleaned++}}}
assert(x==1 AND cleaned==1)''')
ok("finally_overrides_return","control",'''lumlan.defin("f",(),int):{try:{return 1}finally:{return 2}}
assert(function("f",())==2)''')
ok("finally_on_exception_in_except","control",'''var x:(int)=0
try:{try:{raise("first")}except():{raise("second")}finally:{x++}}except():{x+=10}
assert(x==11)''')
ok("nested_target_continue","control",'''var outer:(int)=0
var inner:(int)=0
for(i:(int)=0,i<5,i++):{while(TRUE):{inner++ continue:<"for">} outer++}
assert(outer==0 AND inner==5)''')
ok("or_short_circuit_oob","control",'''list a:(int)=[2,4]
var x:(int)=0
for(i:(int)=0,i<6,i++):{if(i>=2 OR a[i]>0):{x++}}
assert(x==6)''')
ok("and_short_circuit_zero","control",'''var x:(int)=0
for(i:(int)=0,i<4,i++):{if(i!=0 AND 6/%i>1):{x++}}
assert(x==3)''')
ok("closure_capture_per_iteration","scope",'''list closures=[]
for(i:(int)=0,i<4,i++):{var x:(int)=i*10 closures.append(lambda():x)}
assert(closures[0]()==0 AND closures[3]()==30)''')
ok("default_captures_global_shadow","scope",'''var x:(int)=11
lumlan.defin("f",(y:(int).default(x),x:(int).default(2)),int):{return y+x}
var sum:(int)=0
for(x:(int)=0,x<3,x++):{sum+=function("f",())}
assert(sum==39 AND x==11)''')
ok("conditional_call_wide_negative","function",'''lumlan.defin("f",(x:(int)),int):{if(x<0):{return x-9223372036854775808} return x+9223372036854775808}
var sum:(int)=0
for(i:(int)=-3,i<3,i++):{sum+=function("f",(i,))}
assert(sum==-3)''')
ok("mutual_recursion","function",'''lumlan.defin("even",(n:(int)),bool):{if(n==0):{return TRUE} return function("odd",(n-1,))}
lumlan.defin("odd",(n:(int)),bool):{if(n==0):{return FALSE} return function("even",(n-1,))}
assert(function("even",(101,))==FALSE)
assert(function("odd",(101,))==TRUE)''')
ok("recursive_default","function",'''lumlan.defin("f",(n:(int),a:(int).default(1)),int):{if(n==0):{return a} return function("f",(n-1,a*n))}
assert(function("f",(20,))==2432902008176640000)''')
ok("method_const_guard","class",'''lumlan.class(name:(string)="C"):{const value:(int)=3 lumlan.defin("inc",(),VOID):{self.value++}}
var o:(C)=C()
var x:(int)=0
try:{for(i:(int)=0,i<4,i++):{x++ o.inc()}}except():{x+=10}
assert(x==11 AND o.value==3)''')
ok("method_promote_big","class",'''lumlan.class(name:(string)="C"):{var value:(int)=9223372036854775807 lumlan.defin("inc",(),VOID):{self.value++}}
var o:(C)=C()
var p:(C)=o
for(i:(int)=0,i<4,i++):{o.inc() p.inc()}
assert(o.value==9223372036854775815 AND p.value==o.value)''')
ok("unicode_combining_not_grapheme","unicode",'''var s:(string)="é👩‍💻🇫🇷"
var n:(int)=0
for(i:(int)=0,i<3,i++):{n+=s.len()}
assert(n==21)
assert(s[0]=="e" AND s[-1]=="🇷")''')
ok("unicode_growth_cache","unicode",'''var s:(string)="a"
var n:(int)=0
var chars:(string)=""
for(i:(int)=0,i<5,i++):{s+="é" n+=s.len() chars+=s[-1]}
assert(n==20 AND chars=="ééééé")''')
ok("unicode_empty_index_exception","unicode",'''var s:(string)=""
var x:(int)=0
var c:(string)=""
try:{for(i:(int)=0,i<3,i++):{x++ c=s[0]}}except():{x+=10}
assert(x==11 AND c=="")''')
ok("unicode_json_null","unicode",'''var s:(string)='"\\u0000A"'.value()
var n:(int)=0
for(i:(int)=0,i<2,i++):{n+=s.len()}
assert(n==4 AND s[-1]=="A")'''.replace('\\u','\\\\u'))
ok("unicode_literal_escape","unicode",'''var s:(string)='"\\uD83D\\uDE00"'.value()
assert(s=="😀" AND s.len()==1)'''.replace('\\u','\\\\u'))
ok("json_malformed_surrogates","unicode",'''var x:(int)=0
try:{'"\\uD800"'.value()}except():{x++}
try:{'"\\uDC00"'.value()}except():{x++}
assert(x==2)'''.replace('\\u','\\\\u'))
ok("slice_extreme_bounds","unicode",'''var s:(string)="aé中🙂"
assert(s[-999:999]==s)
assert(s[3:1]=="")
assert(s[-2:]=="中🙂")''')
ok("zero_length_tuple","collection",'''tuple t=()
var n:(int)=0
for(x:(int) in t):{n++}
assert(n==0 AND t.len()==0)''')
ok("set_composite_copy","collection",'''list key=[1]
set s={key}
var c:(set)=s.copy()
key.append(2)
assert([1,2] in c AND [1,2] in s)''')
# Numeric equality at the binary64 precision boundary has well-defined engine parity,
# but deliberately do not impose an undocumented choice of language semantics.
out("float_int_equality_boundary","float",'''var a:(int)=9007199254740993
var b:(float)=9007199254740992.0
var hits:(int)=0
for(i:(int)=0,i<3,i++):{if(a==b):{hits++}}
lumlan.cprint(hits,"\\n")''',"0")
out("dict_float_key_rounding_order","collection",'''dict d={}
d[9007199254740992]=1
d[9007199254740993]=2
lumlan.cprint(d[9007199254740992.0],"|",d.len(),"\\n")''')
out("mutable_keys_collision","collection",'''list a=[1]
list b=[2]
dict d={}
d[a]=11
d[b]=22
b[0]=1
lumlan.cprint(d.len(),"|",d[[1]],"|",d[[2]],"\\n")''',"2|11|22")
# Self-referential objects: keep bounded child process, compare with normal equality.
ok("cyclic_list_self_equality","collection",'''list a=[]
a.append(a)
assert(a==a)
assert(a.len()==1)''')
ok("cyclic_deepcopy_guard","collection",'''list a=[]
a.append(a)
var caught:(bool)=FALSE
try:{a.deepCopy()}except():{caught=TRUE}
assert(caught)''')
ok("recursion_depth_300","function",'''lumlan.defin("deep",(n:(int)),int):{if(n==0):{return 0} return 1+function("deep",(n-1,))}
assert(function("deep",(300,))==300)''')
ok("recursion_depth_1500","function",'''lumlan.defin("deep",(n:(int)),int):{if(n==0):{return 0} return 1+function("deep",(n-1,))}
assert(function("deep",(1500,))==1500)''')
ok("union_duplicate_input","collection",'''set a={1,2}
var b:(set)=a.union([2,3,3,4,4])
assert(b.len()==4 AND 4 in b)''')
ok("cyclic_dict_deepcopy_guard","collection",'''dict d={}
d["self"]=d
var caught:(bool)=FALSE
try:{d.deepCopy()}except():{caught=TRUE}
assert(caught)''')
ok("negative_index_min","integer",'''list a:(int)=[3]
var x:(int)=0
var bad:(int)=-9223372036854775808
try:{for(i:(int)=0,i<3,i++):{x++ x+=a[bad]}}except():{x+=10}
assert(x==11)''')
ok("large_key_hash_collisions","collection",'''dict d={}
var base:(int)=2**150
for(i:(int)=0,i<400,i++):{d[base+i]=i}
var sum:(int)=0
for(i:(int)=0,i<400,i++):{sum+=d[base+i]}
assert(d.len()==400 AND sum==79800)''')
# Parser / invalid programs: expected nonzero, not a crash.
for name,src in [
    ("bare_continue_outside","continue"),("return_outside","return 1"),
    ("invalid_target",'while(TRUE):{break:<"for">}'),
    ("unterminated_interpolation",'var s:(string)="\\f{1"'),
    ("malformed_tuple","tuple a=(1,,2)"),
    ("invalid_type","var x:(nonsense)=1")]:
    case(name,"invalid",src,None,True)
# Deterministic random arbitrary-precision arithmetic oracle. Batches reduce process overhead.
rng=random.Random(252)
pool=[-2**127,-2**64,-2**63,-2**63+1,-2**53-1,-1,0,1,2,3,2**53+1,2**63-1,2**63,2**127]
for group in range(10):
    body=[]
    for j in range(16):
        a,b=rng.choice(pool),rng.choice(pool)
        op,calc=rng.choice([("+",lambda a,b:a+b),("-",lambda a,b:a-b),("*",lambda a,b:a*b),("%",lambda a,b:a%b),("/%",lambda a,b:a//b),("BAND",lambda a,b:a&b),("BOR",lambda a,b:a|b),("XOR",lambda a,b:a^b)])
        if op in ("%","/%") and b==0:b=1
        e=calc(a,b);tag=f"{group}_{j}"
        body += [f"var aa{tag}:(int)={a}",f"var bb{tag}:(int)={b}",f"var rr{tag}:(int)=0",f"for(i:(int)=0,i<2,i++):{{rr{tag}=aa{tag} {op} bb{tag}}}",f'assert(rr{tag}=={e},"oracle_{tag}")']
    ok(f"arithmetic_oracle_{group}","random_integer","\n".join(body))
# 2.5.3 regression coverage: both operand orders, signs, fraction and hash parity.
ok("mixed_exact_comparisons","float",'''var a:(int)=9007199254740993
var b:(float)=9007199254740992.0
var hits:(int)=0
for(i:(int)=0,i<3,i++):{if(a>b AND b<a AND a!=b):{hits++}}
assert(hits==3)
assert(-2 < -1.5 AND -1.5 < -1 AND 1 < 1.5 AND 1.5 < 2)
assert(9223372036854775808==9223372036854775808.0)
assert(9223372036854775807<9223372036854775808.0)
assert(2**150+1>2.0**150.0)
assert(math.isfinite(2**2048))
assert(NOT math.isncv(2**2048))''')
ok("exact_numeric_hash","collection",'''dict d={}
d[9007199254740993]=1
d[9007199254740992.0]=2
d[2**150]=3
d[2.0**150.0]=4
d[-0.0]=5
assert(d.len()==4 AND d[9007199254740993]==1 AND d[9007199254740992]==2 AND d[2**150]==4 AND d[0]==5)
set s={2**150,2.0**150.0,2**150+1}
assert(s.len()==2)''')
case("ncv_dict_key","float","dict d={}\nd[math.inf]=1","NCV comparing",True)
case("ncv_set_key","float","set s={math.nan}","NCV comparing",True)
case("ncv_mixed","float","assert(1 < math.inf)","NCV comparing",True)
ok("utf8_slice_bounds","string",'''var s:(string)="aé中z"
assert(s[-3:-1]=="é中" AND s[:2]=="aé" AND s[2:]=="中z" AND s[99:]=="")
s="中文"
assert(s[:1]=="中")''')
ok("redundant_parentheses","parser","assert("+"("*4000+"1"+")"*4000+"==1)\nassert(((1,2))==(1,2))\nassert(((1),2)==(1,2))")
case("parser_deep_expression","parser","assert("+"1+("*2000+"1"+")"*2000+")","Parser nesting limit exceeded",True)
ok("collection_parameter_shortcuts","function",'''lumlan.defin("sum_list",(list l:(int)),return:(int)):{
    var total:(int)=0
    for (x:(int) in l):{total+=x}
    return total
}
lumlan.defin("dict_get",(dict d,key:(string)),return:(int)):{return d[key]}
lumlan.defin("dict_annotated",(dict d:(dct)),return:(int)):{return d.len()}
lumlan.defin("mixed",(list a,dict b:(any),n:(int)),return:(int)):{return a[0]+b["x"]+n}
lumlan.defin("defaults",(default(list l:(int)=[3,4])),return:(int)):{return l[0]}
lumlan.defin("legacy",(l:(lst)),return:(int)):{return l[0]}
assert(function("sum_list",([1,2,3],))==6)
assert(function("dict_get",({"x":8},"x"))==8)
assert(function("dict_annotated",({"x":8},))==1)
assert(function("mixed",([1],{"x":2},3))==6)
assert(function("defaults",())==3)
assert(function("legacy",([9],))==9)
var caught:(int)=0
try:{function("sum_list",([1,"bad"],))}except():{caught++}
try:{function("dict_annotated",([1],))}except():{caught++}
assert(caught==2)''')
ok("lavs_any_scalars","dynamic",'''var a:(any)=0
var b:(any)=0.5
var c:(any)=FALSE
var d:(any)=""
for(i:(int)=0,i<10,i++):{a+=i b+=0.5 c=NOT c d+="x"}
assert(a==45 AND b==5.5 AND c==FALSE AND d=="xxxxxxxxxx")
assert(a.type()=="int" AND b.type()=="float" AND c.type()=="bool" AND d.type()=="string")''')
ok("lavs_float_changes_type","dynamic",'''var x:(any)=1.0
for(i:(int)=0,i<3,i++):{x=2}
assert(x.type()=="int" AND x==2)''')
ok("nested_foreach_snapshot","collection",'''list a:(int)=[1,2,3]
var total:(int)=0
for(i:(int)=0,i<3,i++):{for(x:(int) in a):{total+=x}}
assert(total==18)''')
ok("nested_foreach_mutated_alias","collection",'''list a:(int)=[1,2]
var alias:(lst)=a
var total:(int)=0
for(i:(int)=0,i<3,i++):{alias.append(3) for(x:(int) in a):{total+=x}}
assert(total==27 AND a.len()==5)''')
ok("lvcs_deep_string","function",'''lumlan.defin("r",(n:(int)),string):{if(n==0):{return ""} return function("r",(n-1,))+"x"}
assert(function("r",(3500,)).len()==3500)''')
ok("lvcs_mutual_tail","function",'''lumlan.defin("ev",(n:(int)),bool):{if(n==0):{return TRUE} return function("od",(n-1,))}
lumlan.defin("od",(n:(int)),bool):{if(n==0):{return FALSE} return function("ev",(n-1,))}
assert(function("ev",(100000,)))''')
ok("lvcs_error_propagation","function",'''lumlan.defin("r",(n:(int)),int):{if(n==0):{raise("deep error")} return function("r",(n-1,))+1}
var caught:(bool)=FALSE
try:{function("r",(3000,))}except():{caught=TRUE}
assert(caught)''')
ok("dict_snapshot_exports","collection",'''list key=[1,[2]]
dict d={}
d[key]=9
key[1].append(3)
var keys:(lst)=d.keys()
keys[0][1].append(4)
var items:(lst)=d.items()
items[0][0][1].append(5)
for(k:(any) in d):{k[1].append(6)}
assert(d[[1,[2]]]==9 AND d.len()==1)
assert(NOT ([1,[2,3]] in d))''')
case("dict_cyclic_key","collection",'''list a=[]
a.append(a)
dict d={}
d[a]=1''',"Cyclic dictionary key",True)
# Run independent processes with timeout (one crashing test cannot stop the rest).
def run(path,mode):
    env=dict(os.environ,LUMINO_VM=MODES[mode][0],LUMINO_CLVS=MODES[mode][1])
    try:
        p=subprocess.run([str(EXE),str(path)],cwd=path.parent,env=env,capture_output=True,encoding="utf-8",errors="replace",timeout=8)
        return {"rc":p.returncode,"out":p.stdout.strip(),"err":p.stderr.strip()}
    except subprocess.TimeoutExpired:return {"rc":"TIMEOUT","out":"","err":""}
def summarize(value):
    return {k:(v[:350] if isinstance(v,str) else v) for k,v in value.items()}
summary=Counter()
with tempfile.TemporaryDirectory() as work:
    for name,cat,src,expected,allow_error in CASES:
        path=Path(work)/f"{name}.lmno"
        path.write_text(HEAD+src+"\n",encoding="utf-8")
        results={mode:run(path,mode) for mode in MODES}
        if allow_error:
            good=all(r["rc"]==1 and (expected=="OK" or expected is None or expected in r["err"] or expected in r["out"]) for r in results.values())
            status="PASS" if good else "INVALID_NOT_REJECTED_OR_CRASH"
        else:
            good=all(r["rc"]==0 and (expected is None or r["out"]==expected) for r in results.values())
            signatures={(r["rc"],r["out"]) for r in results.values()}
            status="PASS" if good and len(signatures)==1 else "DIFFERENCE" if len(signatures)>1 else "FAIL"
        summary[status]+=1
        print("EDGE "+json.dumps(dict(name=name,category=cat,status=status,expected=expected,results={k:summarize(v) for k,v in results.items()}),ensure_ascii=True),flush=True)
print("EDGE_SUMMARY "+json.dumps(dict(cases=len(CASES),executions=len(CASES)*len(MODES),**summary)),flush=True)

if summary.get("PASS",0)!=len(CASES):sys.exit(1)
