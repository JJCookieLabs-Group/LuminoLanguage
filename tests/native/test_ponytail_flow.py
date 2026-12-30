"""Independent oracles and exact fallback checks for Generic scalar calls and character branches."""
import os, random, subprocess, sys, tempfile
from pathlib import Path

base, candidate = [Path(s).resolve() for s in sys.argv[1:3]]
modes=[('0','1','1'),('1','1','1'),('1','0','1'),('0','0','0')]
rng=random.Random(49121)
source='''addm //Console//
Console.init()
function leaf(x:(int),y:(int);return:(int)):{
    var z:(int)=x*17+y*3
    if(z%5==1 AND y>0):{return z-19}
    else (if(z%7==0)):{return z*2}
    return z+7
}
function runner(seed:(int),n:(int);return:(int)):{
    var x:(int)=seed
    var total:(int)=0
    for(var i:(int)=0,i<n,i++):{
        x=leaf(x%7919,i-23)
        total+=x
    }
    return total
}
function chars(s:(string),initial:(int);return:(int)):{
    var total:(int)=initial
    for(c:(char) in s):{
        if(c=='a' OR c=='é' OR c=='😀' OR c=='Z'):{total+=3}
        else(if(c==' ' OR c=='b')):{total-=2}
        else():{total+=1}
    }
    return total
}
var global offset:(int)=5
function captures(x:(int);return:(int)):{return x+offset}
function capture_loop(n:(int);return:(int)):{
    var x:(int)=0
    for(var i:(int)=0,i<n,i++):{x=captures(x)}
    return x
}
Console.println(capture_loop(10))
offset=17
Console.println(capture_loop(10))
'''
# Existing syntax spells the global modifier inside the type annotation.
source=source.replace('var global offset:(int)','var offset:(global int)')
expected=['50','170']
source+='''
function prefixA(x:(int),i:(int);return:(int)):{
    var z:(int)=x*17+i*3
    var u:(int)=z%101
    if(u%2==0):{return u+i}
    return u-i
}
function prefixB(x:(int),i:(int);return:(int)):{
    var z:(int)=x*19+i*7
    return z%103
}
var active:(any)=prefixA
function prefix_loop(seed:(int),n:(int);return:(int)):{
    var acc:(int)=seed
    for(var i:(int)=0,i<n,i++):{acc=active(acc,i)}
    return acc
}
function lists(seed:(int),n:(int);return:(int)):{
    list items:(int)=[]
    for(var i:(int)=0,i<n,i++):{items.append(seed+i*3)}
    var acc:(int)=0
    var k:(int)=0
    while(items.len()>0):{
        if(k%2==0):{acc+=items.pop()}
        else():{acc-=items.pop()}
        k++
    }
    return acc
}
'''
for j in range(32):
    seed=rng.choice([rng.randrange(-1000,1000),2**63-20,-2**63+20])
    n=rng.randrange(1,40)
    for name in ('prefixA','prefixB','prefixA'):
        source+=f'active={name}\nConsole.println(prefix_loop({seed},{n}))\n'
        x=seed
        for i in range(n):
            if name=='prefixA':
                u=(x*17+i*3)%101
                x=u+i if u%2==0 else u-i
            else:
                x=(x*19+i*7)%103
        expected.append(str(x))
    source+=f'Console.println(lists({seed},{n}))\n'
    expected.append(str(sum((seed+i*3)*(1 if (n-1-i)%2==0 else -1) for i in range(n))))
for i in range(120):
    seed=rng.randrange(-100000,100000);n=rng.randrange(1,100);x=seed;total=0
    for j in range(n):
        y=j-23;z=(x%7919)*17+y*3
        x=z-19 if z%5==1 and y>0 else z*2 if z%7==0 else z+7
        total+=x
    source+=f'Console.println(runner({seed},{n}))\n';expected.append(str(total))
    st=''.join(rng.choices('azZb é😀中ñΩ',k=rng.randrange(0,100)))
    start=rng.choice([rng.randrange(-1000,1000),2**63-2,-2**63+2])
    value=start+sum(3 if c in 'aé😀Z' else -2 if c in ' b' else 1 for c in st)
    source+=f'Console.println(chars("{st}",{start}))\n';expected.append(str(value))
source+='''
function weighted(s:(string),initial:(int);return:(int)):{
    var total:(int)=initial
    for(c:(char) in s):{
        if(c=='a' OR c=='é'):{total+=9}
        else(if(c=='a' OR c=='😀')):{total-=7}
        else(if(c=='中')):{total+=0}
    }
    return total
}
function fusion(x:(int),n:(int),d:(int);return:(int)):{
    var total:(int)=0
    for(var i:(int)=0,i<n,i++):{
        x=(x*9223372036854775807+i)%d
        total=(total+x)%d
    }
    return total
}
function shadow_list(seed:(int),n:(int);return:(int)):{
    list items:(int)=[seed,seed+1]
    var alias:(lst)=items
    var acc:(int)=0
    for(var i:(int)=0,i<n,i++):{
        items.append(seed+i*3)
        alias[-1]=alias[-1]+i
        acc+=items[-1]
    }
    while(alias.len()>0):{acc+=alias.pop()}
    return acc
}
function copycheck(n:(int);return:(int)):{
    list original:(any)=[n,n+2,n+9]
    list typed:(int)=original
    typed[0]=n+17
    original.append(n-13)
    typed.append(n+6)
    return original[0]+original[original.len()-1]+typed[0]+typed[typed.len()-1]
}
'''
for j in range(48):
    initial=rng.choice([rng.randrange(-999,999),2**63-2,-2**63+2])
    st=''.join(rng.choices('az é😀中ñΩ',k=rng.randrange(0,100)))
    source+=f'Console.println(weighted("{st}",{initial}))\n'
    expected.append(str(initial+sum(9 if c in 'aé' else -7 if c=='😀' else 0 for c in st)))
    x=rng.choice([rng.randrange(-999,999),2**63-2,-2**63+2]);n=rng.randrange(1,20);d=rng.choice([13,-13,2,-2,2**63-5,-2**63+5])
    source+=f'Console.println(fusion({x},{n},{d}))\n'
    total=0
    for i in range(n):
        x=(x*9223372036854775807+i)%d
        total=(total+x)%d
    expected.append(str(total))
    q=rng.choice([rng.randrange(-1000,1000),2**63-2,-2**63+2]); amount=rng.randrange(1,30)
    source+=f'Console.println(shadow_list({q},{amount}))\n'
    expected.append(str(2*sum(q+i*4 for i in range(amount))+2*q+1))
    value=rng.randrange(-1000,1000)
    source+=f'Console.println(copycheck({value}))\n';expected.append(str(4*value+10))
errors={
    'pop_empty': '''function f(n:(int);return:(int)):{
    list items:(int)=[1,2]
    var acc:(int)=0
    for(var i:(int)=0,i<n,i++):{
        acc+=items.pop()
    }
    return acc
}
f(3)
''',
    'overflow_then_div': '''function f(x:(int);return:(int)):{var y:(int)=x*9223372036854775807 return y/%(x-3)}
var v:(int)=0
for(var i:(int)=0,i<5,i++):{v=f(i) v+=1}
''',
    'return_type': '''function f(x:(int);return:(int)):{var y:(int)=x+1 if(x==3):{return TRUE} return y}
var v:(int)=0
for(var i:(int)=0,i<5,i++):{v=f(i) v+=1}
''',
    'global_effect': '''var n:(global int)=0
function f(x:(int);return:(int)):{n+=1 return x+1}
var v:(int)=0
for(var i:(int)=0,i<5,i++):{v=f(i) v+=1}
assert(n==5 AND v==6)
''',
}
def run(exe,path,mode):
    env=dict(os.environ,LUMINO_LEGACY='0',LUMINO_VM=mode[0],LUMINO_LVM_LOCAL=mode[1],LUMINO_CLVS=mode[2])
    r=subprocess.run([str(exe),str(path)],env=env,capture_output=True,encoding='utf8',timeout=90)
    return r.returncode,r.stdout,r.stderr
with tempfile.TemporaryDirectory() as td:
    p=Path(td)/'flow.lmno';p.write_text(source,encoding='utf8')
    oracle=(0,'\n'.join(expected)+'\n','')
    for mode in modes:
        a=run(base,p,mode);assert a==oracle,(mode,a[0],a[1][:120],a[2][:250])
        b=run(candidate,p,mode);assert b==oracle,(mode,b[0],b[1][:120],b[2][:250])
        for name,src in errors.items():
            target=Path(td)/(name+'.lmno');target.write_text(src,encoding='utf8')
            a,b=run(base,target,mode),run(candidate,target,mode)
            assert a==b,(mode,name,a,b)
    for fmt in ('1','2'):
        lmc=Path(td)/f'flow-{fmt}.lmc'
        subprocess.run([str(candidate),'--compile',str(p),'--format',fmt,'-o',str(lmc)],check=True,timeout=90)
        for mode in modes:assert run(candidate,lmc,mode)==oracle,(fmt,mode)
print('PONYTAIL_FLOW_OK',len(expected)*len(modes)*4,len(errors)*len(modes))
