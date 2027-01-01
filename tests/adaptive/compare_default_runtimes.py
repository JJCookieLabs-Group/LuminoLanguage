"""Compare end-to-end source runs using native peak RSS; Java classes are precompiled."""
import argparse,csv,json,os,random,shutil,statistics,subprocess,sys,tempfile,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('lumino');p.add_argument('--probe',required=True);p.add_argument('--lua',default='lua');p.add_argument('--out',required=True);p.add_argument('--repeats',type=int,default=5);a=p.parse_args()
resolve=lambda c:str(Path(shutil.which(c) or c).resolve())
engine=resolve(a.lumino);probe=resolve(a.probe);python=resolve(sys.executable);lua=resolve(a.lua);node=resolve('node');java=resolve('java')
for exe in (engine,probe,python,lua,node,java):assert Path(exe).is_file(),exe
versions={}
for label,exe,flag in [('Lumino',engine,'--version'),('Python',python,'--version'),('Lua',lua,'-v'),('Node.js',node,'--version'),('Java',java,'-version')]:
    v=subprocess.run([exe,flag],capture_output=True,text=True,timeout=10);versions[label]=(v.stdout+v.stderr).splitlines()[0]
print(versions,flush=True)
n=50000;fcount=5000;m=100000
with tempfile.TemporaryDirectory(prefix='lumino-runtime-comparison-') as td:
    root=Path(td)
    fixtures={
      'startup':('42',{
        'lmno':'from #Console# use {println(42)}\n',
        'py':'print(42)\n','lua':'print(42)\n','js':'console.log(42);\n',
        'java':'class Bench {public static void main(String[] args){System.out.println(42);}}'}),
      '50k-statements':(str(n),{
        'lmno':'var x:(int)=0\n'+'x+=1\n'*n+'from #Console# use {println(x)}\n',
        'py':'x=0\n'+'x+=1\n'*n+'print(x)\n',
        'lua':'local x=0\n'+'x=x+1\n'*n+'print(x)\n',
        'js':'let x=0;\n'+'x+=1;\n'*n+'console.log(x);\n',
        # Java has a 64 KiB method bytecode limit: identical increments in 50 methods.
        'java':'class Bench {'+''.join(f'static int step{i}(int x){{'+('x+=1;'*1000)+'return x;}' for i in range(n//1000))+'public static void main(String[] args){int x=0;'+''.join(f'x=step{i}(x);' for i in range(n//1000))+'System.out.println(x);}}'}),
      '5k-functions':(str(fcount),{
        'lmno':''.join(f'function f{i}(x:(int);return:(int)):{{return x+{i}}}\n' for i in range(fcount))+'from #Console# use {println(f4999(1))}\n',
        'py':''.join(f'def f{i}(x):\n  return x+{i}\n' for i in range(fcount))+'print(f4999(1))\n',
        'lua':''.join(f'function f{i}(x) return x+{i} end\n' for i in range(fcount))+'print(f4999(1))\n',
        'js':''.join(f'function f{i}(x){{return x+{i};}}\n' for i in range(fcount))+'console.log(f4999(1));\n',
        'java':'class Bench {'+''.join(f'static int f{i}(int x){{return x+{i};}}' for i in range(fcount))+'public static void main(String[] args){System.out.println(f4999(1));}}'}),
      '100k-list-and-map':(str(3*m*(m-1)//2),{
        'lmno':f'''addm //Console//\nConsole.init()\nlist xs:(int)=[]\ndict d={{}}\nfor(var i:(int)=0,i<{m},i++):{{xs.append(i) d[i]=i*2}}\nvar total:(int)=0\nfor(var i:(int)=0,i<{m},i++):{{total+=xs[i]+d[i]}}\nConsole.println(total)\n''',
        'py':f'xs=[]; d={{}}\nfor i in range({m}):\n xs.append(i); d[i]=i*2\ntotal=0\nfor i in range({m}):\n total+=xs[i]+d[i]\nprint(total)\n',
        'lua':f'local xs={{}}; local d={{}}\nfor i=0,{m-1} do xs[i+1]=i; d[i]=i*2 end\nlocal total=0\nfor i=0,{m-1} do total=total+xs[i+1]+d[i] end\nprint(total)\n',
        'js':f'const xs=[]; const d=new Map();\nfor(let i=0;i<{m};i++){{xs.push(i);d.set(i,i*2);}}\nlet total=0;for(let i=0;i<{m};i++)total+=xs[i]+d.get(i);\nconsole.log(total);\n',
        'java':f'import java.util.*; class Bench {{public static void main(String[] args){{ArrayList<Integer> xs=new ArrayList<>(); HashMap<Integer,Integer> d=new HashMap<>(); for(int i=0;i<{m};i++){{xs.add(i);d.put(i,i*2);}}long total=0;for(int i=0;i<{m};i++)total+=xs.get(i)+d.get(i);System.out.println(total);}}}}'})}
    rows=[];rng=random.Random(265);env=dict(os.environ,LUMINO_LEGACY='0',LUMINO_VM='1',LUMINO_LVM_LOCAL='1');env.pop('NODE_OPTIONS',None);env.pop('JAVA_TOOL_OPTIONS',None);env.pop('_JAVA_OPTIONS',None);env.pop('JDK_JAVA_OPTIONS',None)
    for case,(oracle,sources) in fixtures.items():
        path=root/case;path.mkdir();paths={}
        for extension,source in sources.items():
            target=path/('Bench.java' if extension=='java' else 'bench.'+extension);target.write_text(source,encoding='utf-8');paths[extension]=str(target)
        compiled=subprocess.run([java,'-m','jdk.compiler/com.sun.tools.javac.Main','-d',str(path),paths['java']],capture_output=True,timeout=120)
        assert compiled.returncode==0,(case,compiled.stderr)
        commands={'Lumino OptVM':[engine,paths['lmno']],'Python':[python,paths['py']],'Lua':[lua,paths['lua']],'Node.js':[node,paths['js']],'Node.js (jitless, eager)':[node,'--jitless','--no-lazy',paths['js']],'Java (.class, default)':[java,'-cp',str(path),'Bench'],'Java (.class, -Xint)':[java,'-Xint','-cp',str(path),'Bench']}
        for i in range(a.repeats+1):
            order=list(commands);rng.shuffle(order)
            for name in order:
                start=time.perf_counter();q=subprocess.run([probe,*commands[name]],env=env,capture_output=True,timeout=90);wall=(time.perf_counter()-start)*1000
                assert q.returncode==0 and q.stdout.strip()==oracle.encode(),(case,name,q.stdout,q.stderr)
                peak=int(q.stderr.splitlines()[-1])/1024
                if i:rows.append(dict(case=case,runtime=name,wall_ms=wall,peak_mib=peak))
        print(case,flush=True)
        for name in commands:
            r=[x for x in rows if x['case']==case and x['runtime']==name]
            print('  ',name,round(statistics.median(x['peak_mib'] for x in r),3),'MiB',round(statistics.median(x['wall_ms'] for x in r),3),'ms',flush=True)
report={'versions':versions,'platform':sys.platform,'architecture':os.uname().machine,'notes':'Real peak RSS of complete process. Java compiled before measured execution; Node/Java defaults may JIT. Node jitless/eager and Java -Xint additional comparisons. Java large source split across methods due JVM method size limit. Collections use ordinary native containers; representations differ.','measurements':rows}
Path(a.out).write_text(json.dumps(report,indent=2));
with Path(a.out).with_suffix('.csv').open('w',newline='') as f:w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
print('RUNTIME_COMPARISON_OK',len(rows))
