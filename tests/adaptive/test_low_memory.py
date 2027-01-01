"""Low-memory policy preserves results and avoids early source effects."""
import os,json,subprocess,sys,tempfile
from pathlib import Path
engine=Path(sys.argv[1]).resolve();repo=Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory(prefix="lm-lowmem-") as tmp:
    root=Path(tmp)/"中文"
    root.mkdir();td=root/"temp";td.mkdir()
    env=dict(os.environ,LUMINO_LEGACY="0",LUMINO_CACHE_DIR=str(root/"cache"),LUMINO_DISK_TEMP_DIR=str(td))
    def run(file,*opts,extra=None,profile=False):
        p=subprocess.run(([str(engine),"profile","--json",str(file),*opts] if profile else [str(engine),str(file),*opts]),cwd=root,env=dict(env,**(extra or {})),
                         capture_output=True,encoding="utf-8",errors="replace",timeout=60)
        assert not list(td.iterdir()),("leaked temp",list(td.iterdir()))
        return p.returncode,p.stdout,p.stderr
    src=root/"small.lmno"
    src.write_text('''addm //Console, random//
#[Console, random]#.init()
random.seed(123456)
list a:(int)=[3,1,7,9]
random.shuffle(a)
Console.println(random.randint(1,100),":",random.random(),":",random.uniform(1,3),":",random.choice(a),":",random.sample(a,2),":",a)
''',encoding="utf-8")
    oracle=run(src);assert oracle[0]==0,oracle
    for flags in ([],["--progressive-run"],["--disk-cache"]):
        assert run(src,"--low-memory",*flags)==oracle,(flags,run(src,"--low-memory",*flags),oracle)
    stats=json.loads(run(src,"--low-memory",profile=True)[2].splitlines()[-1])
    assert stats["mode"]=="normal" and stats["low_memory"] is True
    print("PASS deterministic seed and compatible low-memory combinations")
    src.write_text("var x:(int)=0\n"+"x+=1\n"*50000+"from #Console# use {println(x)}\n",encoding="utf-8")
    oracle=run(src);assert oracle[0]==0 and oracle[1].strip()=="50000"
    assert run(src,"--low-memory")==oracle and run(src,"--disk-cache","--low-memory")==oracle
    result=run(src,"--low-memory",profile=True);stats=json.loads(result[2].splitlines()[-1])
    assert result[:2]==oracle[:2] and stats["mode"]=="disk" and stats["low_memory"] and stats["streamed_statements"]==50002
    src.write_text("from #Console# use {println(\"must not print\")}\n"+("pass;\n"*15000)+"var broken:(int)=\n",encoding="utf-8")
    original=run(src);low=run(src,"--low-memory");assert original==low and low[0]!=0 and low[1]=="",(original,low)
    print("PASS automatic mapped large-source strategy, complete syntax validation")
    src.write_text('from #Console# use {println(42)}\n',encoding="utf-8")
    out=root/"file.lmc"
    p=subprocess.run([str(engine),"--compile",str(src),"-o",str(out)],env=env,capture_output=True,timeout=30)
    assert p.returncode==0
    assert run(out,"--low-memory")==run(out)
    assert run(src,"--low-memory","--low-memory")[0]!=0
    print("PASS low-memory policy with compiled LMC")
    for name in ("multitasks","generic_phase2_frames","generic_phase6_frame","generic_phase7_class","generic_phase7_class_args","generic_phase7_rank","generic_phase6_count_set"):
        file=repo/"tests/native"/(name+".lmno")
        for extra in ({"LUMINO_VM":"0","LUMINO_LVM_LOCAL":"0"},{"LUMINO_VM":"1","LUMINO_LVM_LOCAL":"1"}):
            a=run(file,extra=extra);b=run(file,"--low-memory",extra=extra)
            assert a==b and a[0]==0,(name,extra,a,b)
    print("PASS 14 worker, scope, class and collection regression comparisons")
print("ADAPTIVE_LOW_MEMORY_OK")
