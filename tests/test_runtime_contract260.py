"""Public runtime contracts, floating-point edge cases and uncaught diagnostics."""
import os,pathlib,subprocess,sys,tempfile,re,math,random
exe=str(pathlib.Path(sys.argv[1]).resolve())
base=pathlib.Path(__file__).resolve().parents[1]
cases=0
with tempfile.TemporaryDirectory() as temp:
    root=pathlib.Path(temp)
    def run(src,mode,ok=True,error=None,line=None):
        global cases
        path=root/'test.lmno';path.write_text(src,encoding='utf-8')
        vm,local,clvs=mode
        r=subprocess.run([exe,str(path)],env={**os.environ,'LUMINO_LEGACY':'0','LUMINO_VM':vm,'LUMINO_LVM_LOCAL':local,'LUMINO_CLVS':clvs},capture_output=True,encoding='utf-8',timeout=15)
        cases+=1
        assert (r.returncode==0)==ok,(mode,src,r.stdout,r.stderr)
        if error:assert error in r.stderr,(src,r.stderr)
        if line:
            allowed=line if isinstance(line,tuple) else (line,)
            assert any(re.search(r'\bat line '+str(at)+r'\b',r.stderr) for at in allowed),(mode,src,r.stderr)
        assert 'vector::_M_range_check' not in r.stderr,(src,r.stderr)
        return r.stdout
    setup='addm //Console,math,time,random//\n#[Console,math,time,random]#.init()\nlist xs=[3,1,2]\nvar d:(dct)={"a":1}\nvar t:(tuple)=(1,2)\nvar q:(set)=set([2,4])\n'
    bad=[
        'xs.insert(1)','xs.insert(1,2,3)','xs.len(1)','xs.sort(1)','xs.reverse(1)','xs.clear(1)','xs.pop(0,1)','xs.del(0,1)','xs.append()','xs.append(1,2)','xs.contains()','xs.contains(1,2)','xs.copy(1)','xs.deepCopy(1)','xs.find()','xs.count(1,2)','xs.discard()',
        'd.add("x")','d.add("x",2,3)','d.clear(1)','d.del()','d.del("a",2)','d.keys(1)','d.values(1)','d.items(1)','t.len(1)','q.union()','q.intersection(1,2)','q.difference()','q.reverse(1)',
        'math.sqrt()','math.sqrt(4,9)','math.pow(2)','math.pow(2,3,4)','math.isqrt()','math.isqrt(4,9)','math.fsum()','math.fsum([1],2)','math.ldexp(1.0)','math.ulp(1.0,2)','math.fma(1,2)','math.log(2,3,4)','math.factorial()',
        'time.start(1)','time.end()','time.time(1)','time.sleep()','random.random(1)','random.randint(1)','random.uniform(1,2,3)','random.choice()','random.shuffle(xs,1)','random.sample(xs,1,2)'
    ]
    modes=[('1','1','1'),('1','0','1'),('0','0','0'),('1','1','0')]
    for mode in modes:
        for expr in bad:
            run(setup+expr+'\n',mode,False,'ArgumentError:',7)
        valid=setup+'''
var rejected:(int)=0
try:{xs.insert(1)}except():{rejected++}
try:{xs.clear(1)}except():{rejected++}
try:{d.add("b")}except():{rejected++}
try:{d.clear(1)}except():{rejected++}
assert(xs==[3,1,2] AND d=={"a":1} AND rejected==4)
xs.insert(1,9)
assert(xs==[3,9,1,2])
xs.sort()
assert(xs==[1,2,3,9])
xs.reverse()
assert(xs.pop()==1)
assert(xs==[9,3,2])
assert(xs.contains(3) AND xs.len()==3)
assert(d.keys()==["a"])
assert(math.fsum([1e100,1,-1e100])==1.0)
assert(math.fsum([1.0,1e100,-1e100])==1.0)
assert(math.fsum([1.0,1.0e-16,1.0e-16])==1.0000000000000002)
assert(math.fsum([5e-324,5e-324])==1e-323)
assert(math.isinf(math.ulp(math.inf)))
assert(math.ulp(1.7976931348623157e308)==1.99584030953472e292)
assert(math.ulp(1.0)==2.220446049250313e-16)
assert(math.ulp(0.0)==5e-324)
assert(math.isnan(math.ulp(math.nan)))
assert(math.ldexp(1.0,3)==8.0)
assert(math.ldexp(1.0,-1074)==5e-324)
assert(math.ldexp(1.0,-1075)==0.0)
assert(math.sqrt(4)==2.0 AND math.isqrt(4)==2)
assert(math.gcd(10,15,20)==5)
Console.println("CONTRACT_OK")
'''
        assert 'CONTRACT_OK' in run(valid,mode)
        for expr in ['math.ldexp(1.0,4294967296)','math.ldexp(1.0,1024)','math.fsum([1.7976931348623157e308,1.7976931348623157e308])']:
            run(setup+expr+'\n',mode,False,'OverflowError:',7)
        run(setup+'math.fsum([math.inf,-math.inf])\n',mode,False,'ValueError:',7)
        nested='''addm //Console//
Console.init()
function f(n:(int);return:(int)):{
    var x:(int)=0
    for(var i:(int)=0,i<5,i++):{
        x+=n%i
    }
    return x
}
f(8)
'''
        run(nested,mode,False,'ZeroDivisionError:',(5,6) if mode[0]=='1' and mode[1]=='0' else 6)
        run('var n:(int)=7\nn=1/%0\n',mode,False,'ZeroDivisionError:',2)
        assert 'caught' in run('''addm //Console//
Console.init()
try:{var n:(int)=1/%0}except(ZeroDivisionError):{Console.println("caught")}
''',mode)
        readme=(base/'README.md').read_text(encoding='utf-8')
        for example in re.findall(r'~~~lmno\n(.*?)~~~',readme,re.S)[:2]:
            assert run(example,mode).strip()
    # Independent reference, randomized cancellation + subnormal/large magnitudes.
    rng=random.Random(260)
    lines=['from //math// load {fsum}']
    for _ in range(100):
        a,b=[math.ldexp(rng.random(),rng.randrange(-1000,1000)) for _ in range(2)]
        values=[a,b,-a,rng.random(),-b];rng.shuffle(values)
        expected=math.fsum(values)
        lines.append('assert(fsum(['+','.join(map(repr,values))+'])=='+repr(expected)+')')
    run('\n'.join(lines)+'\n',modes[0])
print(f'RUNTIME_CONTRACT_260_OK {cases} independent invocations; arity, state, math, diagnostics and README')
