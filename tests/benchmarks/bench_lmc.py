"""Measure LMC1 vs LMNO using identical programs and one engine.

Usage: python tests/benchmarks/bench_lmc.py PATH/TO/lumino [--repeats N]
Times are medians, in milliseconds. VM=0 is the like-for-like Generic comparison.
No compilation or process overhead is included in the internal calculation timer.
"""
import argparse
import json
import os
import pathlib
import random
import statistics
import subprocess
import tempfile
import time

cli = argparse.ArgumentParser()
cli.add_argument("engine", type=pathlib.Path)
cli.add_argument("--repeats", type=int, default=7)
opt = cli.parse_args()
engine = opt.engine.resolve()
assert opt.repeats >= 3
rng = random.Random(263)
head = """addm //Console, time, rescon, codeExtension//
#[Console, time, rescon, codeExtension]#.init()
"""
def timed(setup, body, result):
    return head + setup + "\nvar started:(float)=time.start()\n" + body + """
var elapsed:(float)=time.end(started)
Console.println("RESULT ", """ + result + """)
Console.println("SECONDS ",elapsed)
Console.println("OPT ",rescon.vm_loops())
Console.println("GEN ",rescon.lvm_generic_loops())
"""

cases = {
    "startup": ('from #Console# use {println("RESULT 42")}\n', "42"),
    "1200_functions": (
        "addm //Console//\nConsole.init()\n" +
        "".join(f"function f{i}(x:(int);return:(int)):{{return x+{i}}}\n" for i in range(1200)) +
        'Console.println("RESULT ",f1199(1))\n', "1200"),
    "integer_1M": (timed("var x:(int)=1", """for (var i:(int)=0,i<1000000,i++):{
    x=(x*17+i)%1000003
}""", "x"), None),
    "calls_500k": (timed("""function step(x:(int),i:(int);return:(int)):{
    return (x*17+i)%1000003
}
var x:(int)=1""", """for (var i:(int)=0,i<500000,i++):{x=step(x,i)}""", "x"), None),
    "collections_200k": (timed("list values:(int)=[]\nvar total:(int)=0", """for (var i:(int)=0,i<200000,i++):{values.append(i)}
for (v:(int) in values):{total+=v}""", "total"), "19999900000"),
    "string_100k": (timed('var s:(string)="abcdefghijklmnoé世界"\nvar total:(int)=0', """for (var i:(int)=0,i<100000,i++):{
    if (s[i%18]=="a"):{total++}
}""", "total"), str((100000+17)//18)),
    "args_100k": (timed("var total:(int)=0", """for (var i:(int)=0,i<100000,i++):{
    if (codeExtension.hasArg("--bench")):{total++}
}""", "total"), "100000"),
}
for case, n in (("integer_1M", 1000000), ("calls_500k", 500000)):
    x = 1
    for i in range(n):
        x = (x*17+i)%1000003
    cases[case] = (cases[case][0], str(x))

def run(args, vm="1"):
    env = dict(os.environ, LUMINO_VM=vm, LUMINO_LEGACY="0", LUMINO_LVM_LOCAL="1")
    start = time.perf_counter_ns()
    result = subprocess.run([str(engine), *map(str,args)], cwd=root, env=env,
                            capture_output=True, encoding="utf-8", errors="replace", timeout=90)
    elapsed = (time.perf_counter_ns()-start)/1e6
    if result.returncode:
        raise RuntimeError(f"{args}, VM={vm}: {result.stderr}\n{result.stdout}")
    return elapsed, result.stdout.strip()

def parse(output, expect):
    result = dict(line.split(" ",1) for line in output.splitlines() if " " in line)
    if result.get("RESULT") != expect:
        raise AssertionError((result, expect))
    return (float(result["SECONDS"])*1000 if "SECONDS" in result else None,
            int(result.get("OPT",0)), int(result.get("GEN",0)))

def median(values): return round(statistics.median(values),6)

print("BENCH_ENV "+json.dumps({"version":subprocess.check_output([str(engine),"--version"],text=True).strip(),
                             "repeats":opt.repeats,"platform":os.sys.platform}),flush=True)
rows = []
with tempfile.TemporaryDirectory() as tmp:
    root = pathlib.Path(tmp)
    for name,(program,expected) in cases.items():
        src=root/(name+".lmno"); compiled=root/(name+".lmc")
        src.write_text(program,encoding="utf-8")
        compilation=[]
        for r in range(opt.repeats+1):
            if compiled.exists(): compiled.unlink()
            dt,_=run(["--compile",src,"-o",compiled])
            if r: compilation.append(dt)
        variants = [(kind,vm) for kind in ("lmno","lmc") for vm in ("1","0")]
        samples = {v:[] for v in variants}
        for rep in range(opt.repeats+2):
            order=variants.copy();rng.shuffle(order)
            for kind,vm in order:
                path=src if kind=="lmno" else compiled
                dt,out=run([path,"--bench"],vm)
                internal,optim,generic=parse(out,expected)
                if rep>=2: samples[(kind,vm)].append((dt,internal,optim,generic))
        row={"name":name,"source_bytes":src.stat().st_size,"bytecode_bytes":compiled.stat().st_size,
             "compile_ms":median(compilation),"result":expected,"modes":{}}
        for (kind,vm), data in samples.items():
            row["modes"][kind+("_default" if vm=="1" else "_generic")]={
                "total_ms":median([v[0] for v in data]),
                "min_total_ms":round(min(v[0] for v in data),6),
                "max_total_ms":round(max(v[0] for v in data),6),
                "calc_ms":median([v[1] for v in data]) if data[0][1] is not None else None,
                "optimized":data[0][2],"generic":data[0][3],
            }
        rows.append(row)
        print("BENCH_RESULT "+json.dumps(row),flush=True)
print("BENCH_COMPLETE",len(rows),flush=True)
