import os,random,subprocess,pathlib,tempfile,sys
root=pathlib.Path(__file__).resolve().parent
candidate=pathlib.Path(sys.argv[1]).resolve()
def literal(x):
    if isinstance(x,bool):return 'TRUE' if x else 'FALSE'
    return repr(float(x))
count=0
with tempfile.TemporaryDirectory(prefix='lum-scalar-random-') as td:
    for dtype in ('float','bool'):
        for seed in range(12):
            rng=random.Random(seed); a=[];lines=['addm //Console//','Console.init()',f'list data:({dtype})=[]']
            def val():return rng.choice([True,False]) if dtype=='bool' else rng.randint(-200,200)/4
            for i in range(120):
                choices=['append','append','append','len','reverse','copy']+(['pop','set','index','insert','del','sort','clear'] if a else [])
                op=rng.choice(choices)
                if op=='append':
                    # produce fresh scalar expressions instead of directly sharing constants
                    v=val();expression=('(1==1)' if v else '(1==0)') if dtype=='bool' else f'({literal(v)}+0.0)';lines.append(f'data.append({expression})');a.append(v)
                elif op=='len':lines.append(f'assert(data.len()=={len(a)})')
                elif op=='reverse':lines.append('data.reverse()');a.reverse()
                elif op=='copy':lines.append('assert(data.copy()==data)')
                elif op=='pop':v=a.pop();lines.append(f'assert(data.pop()=={literal(v)})')
                elif op=='set':k=rng.randrange(len(a));v=val();lines.append(f'data[{k}]={literal(v)}');a[k]=v
                elif op=='index':k=rng.randrange(len(a));lines.append(f'assert(data[{k}]=={literal(a[k])})')
                elif op=='insert':k=rng.randrange(len(a)+1);v=val();lines.append(f'data.insert({k},{literal(v)})');a.insert(k,v)
                elif op=='del':k=rng.randrange(len(a));v=a.pop(k);lines.append(f'assert(data.del({k})=={literal(v)})')
                elif op=='sort':
                    # bool comparison is a language question, so sort only floats
                    if dtype=='float':lines.append('data.sort()');a.sort()
                elif op=='clear':lines.append('data.clear()');a.clear()
                lines.append(f'assert(data.len()=={len(a)})')
            lines.append('assert(data==['+','.join(literal(x) for x in a)+'])');lines.append('Console.println(42)')
            p=pathlib.Path(td)/f'{dtype}-{seed}.lmno';p.write_text('\n'.join(lines)+'\n')
            for vm,local in [('1','1'),('0','1'),('1','0')]:
                env=dict(os.environ,LUMINO_LEGACY='0',LUMINO_VM=vm,LUMINO_LVM_LOCAL=local,LUMINO_LVM_JIT='0')
                for mode in ([],['--disk-cache']):
                    q=subprocess.run([candidate,p,*mode],env=env,capture_output=True,timeout=20,cwd=td);assert q.returncode==0 and q.stdout.strip()==b'42',(dtype,seed,vm,local,mode,q.stdout,q.stderr)
                    count+=1
    semantic=root/'scalar_vectors.lmno'
    for vm,local in [('1','1'),('0','1'),('1','0')]:
        env=dict(os.environ,LUMINO_LEGACY='0',LUMINO_VM=vm,LUMINO_LVM_LOCAL=local,LUMINO_LVM_JIT='0')
        compiled=pathlib.Path(td)/f'semantic-{vm}-{local}.lmc'
        q=subprocess.run([candidate,'--compile',semantic,'-o',compiled],env=env,capture_output=True,timeout=30,cwd=td);assert q.returncode==0,q.stderr
        for command in ([candidate,semantic],[candidate,semantic,'--disk-cache'],[candidate,compiled]):
            q=subprocess.run(command,env=env,capture_output=True,timeout=30,cwd=td);assert q.returncode==0 and q.stdout.strip()==b'42',q
print('SCALAR_VECTORS_OK',count,'randomized cases + aliases, copy, worker snapshots, LMC2')
