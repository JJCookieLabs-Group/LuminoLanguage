"""Measure compact list operations and argv membership; check every result."""
import argparse,json,os,pathlib,random,statistics,subprocess,tempfile
p=argparse.ArgumentParser()
p.add_argument("baseline",type=pathlib.Path);p.add_argument("candidate",type=pathlib.Path)
p.add_argument("--repeats",type=int,default=5)
a=p.parse_args()
engines={"baseline":a.baseline.resolve(),"candidate":a.candidate.resolve()}
common='addm //Console, time, codeExtension//\n#[Console, time, codeExtension]#.init()\n'
seq='list x:(int)=[]\nfor (var i:(int)=0,i<100000,i++):{x.append(i*2)}\n'
nonrun='list x:(int)=[]\nfor (var i:(int)=0,i<100000,i++):{x.append((i*37)%99991)}\n'
repeat='list x:(int)=[]\nfor (var i:(int)=0,i<100000,i++):{x.append(7)}\n'
def wrap(setup,body,result):
    return common+setup+'\nvar t:(float)=time.start()\n'+body+'\nvar ms:(float)=time.end(t)*1000\nConsole.println(ms)\nConsole.println('+result+')\n'
cases={
"run_find":(wrap(seq,'var s:(int)=0\nfor (var i:(int)=0,i<40,i++):{s+=x.find(199998)}','s'),str(40*99999)),
"repeat_count":(wrap(repeat,'var s:(int)=0\nfor (var i:(int)=0,i<40,i++):{s+=x.count(7)}','s'),str(40*100000)),
"vector_find":(wrap(nonrun,'var s:(int)=0\nfor (var i:(int)=0,i<40,i++):{s+=x.find(-1)}','s'),"-40"),
"reverse":(wrap(seq,'for (var i:(int)=0,i<40,i++):{x.reverse()}','x[99999]'),"199998"),
"pop":(wrap(seq,'var s:(int)=0\nfor (var i:(int)=0,i<1000,i++):{s+=x.pop()}','s'),str(sum(range(198000,200000,2)))),
"clear":(wrap(seq,'x.clear()','x.len()'),"0"),
"argv_1k":(wrap('','var s:(int)=0\nfor (var i:(int)=0,i<40000,i++):{if (codeExtension.hasArg("--flag-999")):{s++}}','s'),"40000")
}
rng=random.Random(263)
with tempfile.TemporaryDirectory() as td:
    root=pathlib.Path(td)
    for case,(src,expected) in cases.items():
        path=root/(case+".lmno");path.write_text(src,encoding="utf-8")
        args=[f"--flag-{i}" for i in range(1000)] if case=="argv_1k" else []
        samples={k:[] for k in engines}
        for rep in range(a.repeats+1):
            order=list(engines);rng.shuffle(order)
            for k in order:
                r=subprocess.run([str(engines[k]),str(path),*args],cwd=root,
                    env=dict(os.environ,LUMINO_VM="1",LUMINO_LEGACY="0",LUMINO_CLVS="1"),
                    capture_output=True,text=True,encoding="utf-8",timeout=60)
                assert r.returncode==0,(case,k,r.stderr)
                ms,result=r.stdout.strip().splitlines();assert result==expected,(case,k,result,expected)
                if rep:samples[k].append(float(ms))
        b,c=map(statistics.median,(samples["baseline"],samples["candidate"]))
        print(json.dumps({"case":case,"baseline_ms":b,"candidate_ms":c,"speedup":b/c if c else None,"samples":samples}),flush=True)
