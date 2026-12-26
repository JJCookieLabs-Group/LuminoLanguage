#!/usr/bin/env python3
"""Measure verified launches on one runner, recording unavailable runtimes."""
import argparse, csv, json, os, pathlib, platform, random, re, shlex, shutil, statistics, subprocess, sys, time
from cases import CASES

def reference(n):
    x,s=1,0
    for _ in range(n):
        x=(3*x+1)%9973
        s=(s+x)%1000003
    return s
def event(tag, data): print(tag+" "+json.dumps(data,ensure_ascii=False),flush=True)
def cmd_run(cmd,cwd=None,stdin=None,timeout=60,env=None):
    return subprocess.run(cmd,cwd=cwd,input=stdin,text=True,encoding="utf-8",errors="replace",capture_output=True,timeout=timeout,env=env)
def install(cases):
    env=dict(os.environ,DEBIAN_FRONTEND="noninteractive")
    # Install only packages needed by an absent command; apt metadata is a live check.
    pkgset=set()
    for c in cases:
        commands=[c['run'][0]]+[x[0] for x in c['build']]
        if c.get("always_install") or any(not x.startswith(("./","{")) and not shutil.which(x) for x in commands):
            pkgset.update(c["pkg"])
    avail=[]
    for p in sorted(pkgset):
        try:
            r=cmd_run(["apt-cache","show",p],timeout=10)
            if r.returncode==0 and "Package:" in r.stdout: avail.append(p)
            else: event("PACKAGE_UNAVAILABLE",{"package":p})
        except Exception as e: event("PACKAGE_UNAVAILABLE",{"package":p,"error":str(e)})
    for start in range(0,len(avail),8):
        batch=avail[start:start+8]
        print("Installing",batch,flush=True)
        try:
            p=subprocess.run(["sudo","apt-get","install","-y","--no-install-recommends",*batch],env=env,timeout=300)
            if p.returncode==0:continue
        except subprocess.TimeoutExpired:pass
        for p in batch:
            try:subprocess.run(["sudo","apt-get","install","-y","--no-install-recommends",p],env=env,timeout=180)
            except Exception as e:event("PACKAGE_ERROR",{"package":p,"error":str(e)})

def prepare(c,root,lumino):
    name=c["name"]
    cwd=root/re.sub(r"[^a-zA-Z0-9]+","_",name);cwd.mkdir(exist_ok=True,parents=True)
    (cwd/c["file"]).write_text(c["src"],encoding="utf-8")
    (cwd/"input.xml").write_text("<input/>")
    if name=="WebAssembly (WAT)":
        (cwd/"wasm-wrapper.js").write_text('const fs=require("fs");WebAssembly.instantiate(fs.readFileSync("main.wasm")).then(x=>console.log(x.instance.exports.bench(+fs.readFileSync(0,"utf8"))));')
    run=[v.replace("{lumino}",str(lumino)) for v in c["run"]]
    builds=c["build"]
    if name=="Gleam":
        (cwd/"src").mkdir(exist_ok=True)
        (cwd/"src"/"main.gleam").write_text(c["src"],encoding="utf-8")
        (cwd/"gleam.toml").write_text('name = "main"\nversion = "1.0.0"\ntarget = "erlang"\n')
        (cwd/"src"/"bench_io.erl").write_text('-module(bench_io).\n-export([n/0,emit/1]).\nn()->{ok,[N]}=io:fread("","~d"),N.\nemit(N)->io:format("~B~n",[N]),nil.\n')
        builds=[["gleam","build"]]
        run=["erl","-noshell","-pa","build/dev/erlang/main/ebin","-eval","main:main(),halt()."]
    if name=="C#":
        if not shutil.which("dotnet"):raise FileNotFoundError("dotnet SDK not found")
        # No Nuget dependencies; choose the installed SDK target version.
        sdks=cmd_run(["dotnet","--list-sdks"],cwd).stdout.splitlines()
        if not sdks:raise FileNotFoundError("dotnet SDK not found")
        target="net"+sdks[-1].split(".")[0]+".0"
        (cwd/"app.csproj").write_text('<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><OutputType>Exe</OutputType><TargetFramework>'+target+'</TargetFramework><Optimize>true</Optimize></PropertyGroup></Project>')
        builds=[["dotnet","build","app.csproj","-c","Release","--nologo","--ignore-failed-sources"]]
        run=["dotnet",f"bin/Release/{target}/app.dll"]
    if name=="XSLT":
        candidates=list(pathlib.Path("/usr/share/java").glob("*axon*jar"))
        if not candidates:raise FileNotFoundError("Saxon HE jar not found")
        run[2]="/usr/share/java/*"
    if name=="BQN":
        if not shutil.which(run[0]) and shutil.which("bqn"):run[0]="bqn"
    if name=="Squirrel":
        if not shutil.which(run[0]) and shutil.which("squirrel"):run[0]="squirrel"
    if name=="Cython":builds=[["cython3","--embed","-3","main.pyx","-o","main.c"],["bash","-c","gcc -O2 main.c -o app $(/usr/bin/python3-config --embed --cflags --ldflags)"]]
    if name=="SQLite SQL":run=["sqlite3",":memory:","-cmd",".parameter init","-cmd",".parameter set :n {n}",".read main.sql"]
    if name=="Factor" and not shutil.which("factor-lang"):raise FileNotFoundError("Factor programming-language executable not found")
    if name=="J" and not shutil.which("ijconsole"):raise FileNotFoundError("J interpreter ijconsole not installed (Java jconsole is not J)")
    if name=="J":run[0]="ijconsole"
    if name=="AngelScript":raise FileNotFoundError("no verified dynamic-input shell for this runtime")
    for cmd in [*builds,run]:
        if not cmd[0].startswith("./") and not shutil.which(cmd[0]):
            raise FileNotFoundError(cmd[0]+" not found")
    t=time.perf_counter()
    for cmd in builds:
        p=cmd_run(cmd,cwd,timeout=180)
        if p.returncode!=0:raise RuntimeError("build: "+(p.stdout+p.stderr)[-900:])
    return cwd,run,(time.perf_counter()-t if builds else None)

def invoke(name,cwd,run,n,env):
    cmd=[v.replace("{n}",str(n)) for v in run]
    inp=str(n)+"\n"
    if name=="GNU Prolog":inp=str(n)+".\n"
    if name=="K":inp="bench["+str(n)+"]\n\\\\\n"
    if name=="Gnuplot":pass
    if name=="Futhark":inp=str(n)+"i32\n"
    t=time.perf_counter_ns()
    p=cmd_run(cmd,cwd,inp,timeout=90 if name in ("fish","Logo") else 25,env=env)
    ms=(time.perf_counter_ns()-t)/1e6
    if p.returncode!=0:raise RuntimeError(f"exit {p.returncode}: "+(p.stdout+p.stderr)[-600:])
    out=p.stderr if name in ("Gnuplot","Zig","ChucK") and not p.stdout.strip() else p.stdout
    # Tool banners may be present; the last standalone integer is the program result.
    values=re.findall(r"^\s*([+-]?\d+)(?:\.0+)?\s*$",out,re.M)
    if name=="Futhark":values=re.findall(r"^\s*([+-]?\d+)i32\s*$",out,re.M)
    if name=="ChucK":values=re.findall(r"^\s*([+-]?\d+)\s*:\(int\)\s*$",out,re.M)
    if name=="Maxima":values=re.findall(r"BENCH_RESULT\s+([+-]?\d+)",out)
    if name=="BASIC (Bywater)":values=re.findall(r"BENCH_RESULT\s+([+-]?\d+)(?:\.0+)?",out)
    if not values:raise RuntimeError("no integer result: "+out[-500:])
    actual=int(values[-1])
    if actual!=EXPECTED[n]:raise RuntimeError(f"wrong result n={n}: expected {EXPECTED[n]}, got {actual}")
    return ms

parser=argparse.ArgumentParser()
parser.add_argument("lumino",type=pathlib.Path)
parser.add_argument("--install",action="store_true")
parser.add_argument("--only",nargs="+")
parser.add_argument("--samples",type=int,default=3)
parser.add_argument("--small",type=int,default=100000)
parser.add_argument("--large",type=int,default=1000000)
parser.add_argument("--out",type=pathlib.Path,default=pathlib.Path("results100"))
a=parser.parse_args()
assert len(CASES)>=100 and len({c["name"] for c in CASES})==len(CASES)
a.out.mkdir(exist_ok=True,parents=True)
a.out=a.out.resolve()
root=a.out/"programs"
selected=[c for c in CASES if not a.only or c["name"] in a.only]
if a.install:install(selected)
if hasattr(os,"sched_getaffinity"):
    os.sched_setaffinity(0,{min(os.sched_getaffinity(0))})
EXPECTED={n:reference(n) for n in [0,1,10,101,a.small,a.large]}
cpu=pathlib.Path("/proc/cpuinfo").read_text().split("model name",1)[-1].split("\n",1)[0].strip(": \t") if pathlib.Path("/proc/cpuinfo").exists() else platform.processor()
meta=dict(expected=EXPECTED,platform=platform.platform(),cpu=cpu,samples=a.samples,small=a.small,large=a.large,commit=os.getenv("ENGINE_SHA","local"),planned_languages=len(CASES),selected_languages=len(selected))
event("BENCH_META",meta)
results=[]
def persist():
    (a.out/"results.json").write_text(json.dumps({"meta":meta,"results":results},indent=2,ensure_ascii=False))
    with open(a.out/"results.csv","w",newline="") as f:
        cols=["name","kind","status","zero_ms","small_ms","large_ms","increment_ms","compile_s","error"]
        w=csv.DictWriter(f,fieldnames=cols,extrasaction="ignore");w.writeheader();w.writerows(results)
    ranked=sorted((r for r in results if r["status"]=="pass"),key=lambda r:r["large_ms"])
    lines=["# Classical 100-language integer benchmark","","Same runner, same recurrence, exact checksum, medians of cold launches. Compilation excluded. Startup is included; delta is only a rough estimate.","",f"Verified: {len(ranked)}/{len(results)} configurations, {len({r['name'].split(' (')[0] if r['name'].startswith('Lumino (') else r['name'] for r in ranked})} distinct language/dialect targets. Lumino VM modes do not count as extra languages.","","| Rank | Language | Runtime | 0 work ms | 100k / small ms | 1M / large ms | Increment ms |","|---:|---|---|---:|---:|---:|---:|"]
    for i,r in enumerate(ranked,1):lines.append(f"| {i} | {r['name']} | {r['kind']} | {r['zero_ms']:.3f} | {r['small_ms']:.3f} | {r['large_ms']:.3f} | {r['increment_ms']:.3f} |")
    lines+=["","## Not ranked",""]+[f"- {r['name']}: {r['status']} — {r.get('error','')[:200]}" for r in results if r["status"]!="pass"]
    (a.out/"report.md").write_text("\n".join(lines)+"\n")
    return len(ranked)
for c in selected:
    name=c["name"];base=dict(name=name,kind=c["kind"])
    try:
        cwd,run,compile_s=prepare(c,root,a.lumino.resolve())
    except Exception as e:
        row=base|{"status":"unavailable" if isinstance(e,FileNotFoundError) else "build_failed","error":str(e)}
        results.append(row);event("BENCH_RESULT",row);persist();continue
    for mode in (["Optimized","Generic"] if name=="Lumino" else [None]):
        row=base.copy()
        env=os.environ.copy()
        if mode:
            row["name"]="Lumino ("+mode+")"
            env["LUMINO_VM"]="1" if mode=="Optimized" else "0"
            env["LUMINO_LVM_LOCAL"]="1" if mode=="Optimized" else "0"
        try:
            for n in (1,10,101):invoke(name,cwd,run,n,env)
            samples={n:[] for n in (0,a.small,a.large)}
            for i in range(a.samples):
                ns=list(samples)
                random.Random(i).shuffle(ns)
                for n in ns:samples[n].append(invoke(name,cwd,run,n,env))
            zero,small,large=(statistics.median(samples[n]) for n in (0,a.small,a.large))
            row.update(status="pass",zero_ms=zero,small_ms=small,large_ms=large,increment_ms=large-zero,compile_s=compile_s,raw_ms=samples)
        except Exception as e:row.update(status="run_failed",error=str(e),compile_s=compile_s)
        results.append(row);event("BENCH_RESULT",row);persist()
print("BENCH_COMPLETE",persist(),"/",len(results),flush=True)
