"""Same-runner 32-language general benchmark, with historical Lumino variants and RSS snapshots."""
from workloads import enhance
import argparse
import math
import platform
import os, sys, json, statistics, subprocess, selectors, time, pathlib, shutil
parser=argparse.ArgumentParser()
parser.add_argument("candidate",type=pathlib.Path)
parser.add_argument("--lumino-211",type=pathlib.Path,required=True)
parser.add_argument("--samples",type=int,default=3)
parser.add_argument("--count",type=int,default=200000)
parser.add_argument("--only",nargs="+")
args=parser.parse_args()
N=args.count
if N<=0 or args.samples<=0:parser.error("count and samples must be positive")
root=pathlib.Path("general-work").resolve(); root.mkdir(exist_ok=True)
lumino=args.candidate.resolve()
cases=[]
def add(name,kind,filename,source,build,run):
    cases.append((name,kind,filename,source,build,run))
add("Lumino","LVM","main.lmno",'''addm //lumlan//
lumlan.init()
lumlan.cprint("READY\n")
var n:(int)
lumlan.cscan(n)
list a:(int)=[]
var total:(int)=0
for(i:(int)=0,i<n,i++):{a.append(i)}
for(x:(int) in a):{total+=x}
lumlan.cprint("RESULT ",total,"\n")
var stop:(int)
lumlan.cscan(stop)
lumlan.cprint(a[n-1],"\n")
'''.replace('"READY\n"','"READY\\n"').replace('"\n"','"\\n"'),[],[str(lumino),"main.lmno"])
add("C","native","main.c",'''#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
int main(){puts("READY");fflush(stdout);int n;scanf("%d",&n);int64_t *a=malloc(n*sizeof(*a)),s=0;for(int i=0;i<n;i++)a[i]=i;for(int i=0;i<n;i++)s+=a[i];printf("RESULT %lld\n",(long long)s);fflush(stdout);int x;scanf("%d",&x);printf("%lld\n",(long long)a[n-1]);free(a);}
'''.replace('\n"',r'\n"'),[["gcc","-O2","main.c","-o","app"]],["./app"])
add("C++","native","main.cpp",'''#include <iostream>
#include <vector>
int main(){std::cout<<"READY"<<std::endl;int n;std::cin>>n;std::vector<long long>a(n);long long s=0;for(int i=0;i<n;i++)a[i]=i;for(auto x:a)s+=x;std::cout<<"RESULT "<<s<<std::endl;int z;std::cin>>z;std::cout<<a.back()<<std::endl;}
''',[["g++","-O2","main.cpp","-o","app"]],["./app"])
add("Rust","native","main.rs",'''use std::io::{self,Write};
fn read()->usize{let mut b=String::new();io::stdin().read_line(&mut b).unwrap();b.trim().parse().unwrap()}
fn main(){println!("READY");io::stdout().flush().unwrap();let n=read();let a:Vec<i64>=(0..n as i64).collect();let s:i64=a.iter().sum();println!("RESULT {}",s);io::stdout().flush().unwrap();read();println!("{}",a[n-1]);}
''',[["rustc","-O","main.rs","-o","app"]],["./app"])
add("Go","native","main.go",'''package main
import "fmt"
func main(){fmt.Println("READY");var n int;fmt.Scan(&n);a:=make([]int64,n);var s int64;for i:=range a{a[i]=int64(i)};for _,v:=range a{s+=v};fmt.Println("RESULT",s);var z int;fmt.Scan(&z);fmt.Println(a[n-1])}
''',[["go","build","-o","app","main.go"]],["./app"])
add("Java","JVM","Main.java",'''import java.io.*;
public class Main{public static void main(String[] args)throws Exception{var r=new BufferedReader(new InputStreamReader(System.in));System.out.println("READY");int n=Integer.parseInt(r.readLine());long[] a=new long[n];for(int i=0;i<n;i++)a[i]=i;long s=0;for(long item:a)s+=item;System.out.println("RESULT "+s);r.readLine();System.out.println(a[n-1]);}}
''',[["javac","Main.java"]],["java","Main"])
add("Kotlin","JVM","Main.kt",'''fun main(){println("READY");val n=readLine()!!.toInt();val a=LongArray(n){it.toLong()};var s=0L;for(x in a)s+=x;println("RESULT $s");readLine();println(a[n-1])}
''',[["kotlinc","Main.kt","-include-runtime","-d","app.jar"]],["java","-jar","app.jar"])
add("C#",".NET","Program.cs",'''using System;
Console.WriteLine("READY");int n=int.Parse(Console.ReadLine()!);long[] a=new long[n];long s=0;for(int i=0;i<n;i++)a[i]=i;foreach(long x in a)s+=x;Console.WriteLine("RESULT "+s);Console.ReadLine();Console.WriteLine(a[n-1]);
''',[["dotnet","new","console","--no-restore","--force","-o","project"],["cp","Program.cs","project/Program.cs"],["dotnet","build","project","-c","Release","-o","out"]],["dotnet","out/project.dll"])
add("F#",".NET","Program.fs",'''open System
printfn "READY"
let n = int (Console.ReadLine())
let a = Array.init n int64
let s = Array.sum a
printfn "RESULT %d" s
Console.ReadLine() |> ignore
printfn "%d" a[n-1]
''',[["dotnet","new","console","-lang","F#","--no-restore","--force","-o","project"],["cp","Program.fs","project/Program.fs"],["dotnet","build","project","-c","Release","-o","out"]],["dotnet","out/project.dll"])
add("Swift","native","main.swift",'''import Glibc
print("READY");fflush(stdout)
let n=Int(readLine()!)!
let a=(0..<n).map{Int64($0)}
var s:Int64=0
for x in a{s+=x}
print("RESULT \(s)");fflush(stdout)
_ = readLine()
print(a[n-1])
''',[["swiftc","-O","main.swift","-o","app"]],["./app"])
add("Fortran","native","main.f90",'''program main
use iso_fortran_env, only: int64, output_unit
implicit none
integer :: n,i,z
integer(int64), allocatable :: a(:)
integer(int64) :: s
print '(A)', 'READY'
flush(output_unit)
read(*,*) n
allocate(a(n))
do i=1,n
a(i)=i-1
end do
s=sum(a)
print '(A,I0)', 'RESULT ',s
flush(output_unit)
read(*,*) z
print '(I0)', a(n)
end program
''',[["gfortran","-O2","main.f90","-o","app"]],["./app"])
add("Ada","native","main.adb",'''with Ada.Text_IO; use Ada.Text_IO;
procedure Main is
   N : Integer;
   package IO is new Ada.Text_IO.Integer_IO(Long_Long_Integer);
   type Values is array(Integer range <>) of Long_Long_Integer;
   type Ptr is access Values;
   A : Ptr; S : Long_Long_Integer := 0;
begin
   Put_Line("READY"); Flush;
   N := Integer'Value(Get_Line);
   A := new Values(0..N-1);
   for I in A'Range loop A(I):=Long_Long_Integer(I); end loop;
   for I in A'Range loop S:=S+A(I); end loop;
   Put("RESULT "); IO.Put(S,Width=>0); New_Line; Flush;
   declare Z : constant String := Get_Line; begin null; end;
   IO.Put(A(N-1),Width=>0); New_Line;
end Main;
''',[["gnatmake","-O2","main.adb","-o","app"]],["./app"])
add("Pascal","native","main.pas",'''program bench;
var a:array of Int64; i,n,z:longint;s:Int64;
begin
writeln('READY');flush(output);readln(n);setlength(a,n);
for i:=0 to n-1 do a[i]:=i;
s:=0;for i:=0 to n-1 do s:=s+a[i];
writeln('RESULT ',s);flush(output);readln(z);writeln(a[n-1]);
end.
''',[["fpc","-O2","-oapp","main.pas"]],["./app"])
add("Nim","native","main.nim",'''import strutils
echo "READY"
flushFile(stdout)
let n=parseInt(readLine(stdin))
var a=newSeq[int64](n)
for i in 0..<n: a[i]=int64(i)
var s:int64=0
for x in a: s+=x
echo "RESULT ",s
flushFile(stdout)
discard readLine(stdin)
echo a[n-1]
''',[["nim","c","-d:release","--out:app","main.nim"]],["./app"])
add("OCaml","native","main.ml",'''let () =
  print_endline "READY"; flush stdout;
  let n = int_of_string (read_line ()) in
  let a = Array.init n Fun.id in
  let s = Array.fold_left (+) 0 a in
  Printf.printf "RESULT %d\n%!" s;
  ignore (read_line ()); Printf.printf "%d\n" a.(n-1)
'''.replace('\n%!',r'\n%!').replace('\n"',r'\n"'),[["ocamlopt","-O2","main.ml","-o","app"]],["./app"])
add("Haskell","native","Main.hs",'''import Data.Array.Unboxed
import Data.Int
import Data.List (foldl')
import System.IO
main = do
  hSetBuffering stdout LineBuffering
  putStrLn "READY"
  n <- readLn :: IO Int
  let a = listArray (0,n-1) [0..fromIntegral n-1] :: UArray Int Int64
  let s = foldl' (+) 0 (elems a)
  putStrLn ("RESULT " ++ show s)
  _ <- getLine
  print (a ! (n-1))
''',[["ghc","-O2","Main.hs","-o","app"]],["./app"])
add("Python","interpreter","main.py",'''print("READY",flush=True)
n=int(input())
a=list(range(n))
s=sum(a)
print("RESULT",s,flush=True)
input()
print(a[-1])
''',[],["python3","main.py"])
add("Ruby","interpreter","main.rb",'''$stdout.sync=true
puts "READY"
n=gets.to_i
a=(0...n).to_a
s=a.sum
puts "RESULT #{s}"
gets
puts a[-1]
''',[],["ruby","main.rb"])
add("Perl","interpreter","main.pl",'''$|=1;print "READY\\n";my $n=<STDIN>;chomp $n;my @a=(0..$n-1);my $s=0;$s+=$_ for @a;print "RESULT $s\\n";<STDIN>;print "$a[-1]\\n";
''',[],["perl","main.pl"])
add("PHP","interpreter","main.php",'''<?php
echo "READY\\n";flush();$n=(int)trim(fgets(STDIN));$a=range(0,$n-1);$s=array_sum($a);echo "RESULT $s\\n";flush();fgets(STDIN);echo $a[$n-1], "\\n";
''',[],["php","main.php"])
add("Lua","VM","main.lua",'''print("READY");io.flush()
local n=tonumber(io.read())
local a={}
for i=1,n do a[i]=i-1 end
local s=0
for i=1,n do s=s+a[i] end
print("RESULT "..s);io.flush()
io.read();print(a[n])
''',[],["lua5.4","main.lua"])
add("JavaScript","V8","main.js",'''const fs=require("fs");
function read(){let a=Buffer.alloc(1),s="";while(fs.readSync(0,a,0,1,null)>0&&a[0]!==10)s+=a.toString();return Number(s);}
console.log("READY");const n=read();const a=Array.from({length:n},(_,i)=>i);let s=0;for(let i=0;i<n;i++)s+=a[i];console.log("RESULT",s);read();console.log(a[n-1]);
''',[],["node","main.js"])
add("Tcl","interpreter","main.tcl",'''puts READY
flush stdout
gets stdin n
set a {}
for {set i 0} {$i<$n} {incr i} {lappend a $i}
set s 0
foreach x $a {incr s $x}
puts "RESULT $s"
flush stdout
gets stdin z
puts [lindex $a end]
''',[],["tclsh","main.tcl"])
add("Bash","shell","main.sh",'''echo READY
read -r n
a=()
for ((i=0;i<n;i++)); do a[i]=$i; done
s=0
for x in "${a[@]}"; do ((s+=x)); done
echo "RESULT $s"
read -r z
echo "${a[n-1]}"
''',[],["bash","main.sh"])
add("AWK","interpreter","main.awk",'''BEGIN {
 print "READY"; fflush(); getline n;
 for(i=0;i<n;i++)a[i]=i;
 s=0;for(i=0;i<n;i++)s+=a[i];
 printf "RESULT %.0f\\n",s;fflush();getline z;print a[n-1];
}
''',[],["gawk","-f","main.awk"])
add("R","interpreter","main.R",'''con <- file("stdin","r")
cat("READY\\n");flush(stdout())
n <- as.integer(readLines(con,n=1))
a <- vector("double",n)
for(i in seq_len(n)) a[i] <- i-1
s <- sum(a)
cat(sprintf("RESULT %.0f\\n",s));flush(stdout())
invisible(readLines(con,n=1));cat(a[n],"\\n")
''',[],["Rscript","--vanilla","main.R"])
add("Scheme (Guile)","VM","main.scm",'''(display "READY")(newline)(force-output)
(define n (read))
(define a (make-vector n))
(do ((i 0 (+ i 1))) ((= i n)) (vector-set! a i i))
(define s 0)
(do ((i 0 (+ i 1))) ((= i n)) (set! s (+ s (vector-ref a i))))
(display "RESULT ")(display s)(newline)(force-output)
(read)(display (vector-ref a (- n 1)))(newline)
''',[],["guile","--no-auto-compile","main.scm"])
add("Racket","VM","main.rkt",'''#lang racket
(displayln "READY")(flush-output)
(define n (string->number (read-line)))
(define a (build-vector n values))
(define s (for/sum ([x (in-vector a)]) x))
(printf "RESULT ~a~n" s)(flush-output)
(read-line)(displayln (vector-ref a (- n 1)))
''',[],["racket","main.rkt"])
add("Erlang","BEAM","main.erl",'''-module(main).
-export([run/0]).
run() ->
 io:format("READY~n"), N=list_to_integer(string:trim(io:get_line(""))),
 A=lists:seq(0,N-1), S=lists:sum(A), io:format("RESULT ~B~n",[S]),
 io:get_line(""),io:format("~B~n",[lists:last(A)]),halt().
''',[["erlc","main.erl"]],["erl","-noshell","-pa",".","-s","main","run"])
add("Elixir","BEAM","main.exs",'''IO.puts("READY")
n=IO.gets("") |> String.trim() |> String.to_integer()
a=Enum.to_list(0..(n-1))
s=Enum.sum(a)
IO.puts("RESULT #{s}")
IO.gets("")
IO.puts(List.last(a))
''',[],["elixir","main.exs"])
add("D","native","main.d",r'''import std.stdio, std.conv, std.string;
void main(){writeln("READY");stdout.flush();auto n=readln().strip.to!int;auto a=new long[n];long s=0;foreach(i;0..n)a[i]=i;foreach(item;a)s+=item;writeln("RESULT ",s);stdout.flush();readln();writeln(a[$-1]);}
''',[["gdc","-O2","main.d","-o","app"]],["./app"])
add("PowerShell","VM","main.ps1",r'''[Console]::WriteLine("READY")
$n=[int][Console]::ReadLine()
$a=[long[]]::new($n)
[long]$s=0
for($i=0;$i -lt $n;$i++){$a[$i]=$i}
foreach($x in $a){$s+=$x}
[Console]::WriteLine("RESULT $s")
[void][Console]::ReadLine()
[Console]::WriteLine($a[$n-1])
''',[],["pwsh","-NoProfile","-File","main.ps1"])
# Every version executes exactly the same program; only executable and VM mode differ.
original=cases[0]
variants=[]
variant_env={}
for version,exe in (("2.5.11",args.lumino_211),("2.5.12",lumino)):
    if exe is None:continue
    for vm,mode in (("1",""),("0"," (generic)")):
        name="Lumino "+version+mode
        variants.append((name,"LVM",original[2],original[3],[],[str(exe.resolve()),original[2]]))
        variant_env[name]={"LUMINO_VM":vm,"LUMINO_CLVS":"1"}
cases=variants+cases[1:]
PHASES=("int","float","call","string","collection")
x=1; f=0.5
for i in range(N):
    x=(x*17+i)%1000003
    f=f*0.99999+(i%97)*0.00001
EXPECTED={"int":x,"float":f,"call":x,"string":sum(len("lumino"+str(i%1000)) for i in range(N)),"collection":N*(N-1)//2}
def memory(pid):
    # RSS counts mapped shared pages; PSS apportions them. VmHWM is Linux's
    # approximate peak resident-set statistic. No compiler process is counted.
    values={}
    with open(f"/proc/{pid}/smaps_rollup") as f:
        for l in f:
            if l.startswith("Rss:"):values["rss"]=int(l.split()[1])*1024
            if l.startswith("Pss:"):values["pss"]=int(l.split()[1])*1024
    with open(f"/proc/{pid}/status") as f:
        for l in f:
            if l.startswith("VmHWM:"):values["peak"]=int(l.split()[1])*1024
    if "rss" not in values:raise RuntimeError("RSS not available")
    values["peak"]=max(values.get("peak",0),values["rss"])
    return values
def read_line(p, timeout=90):
    with selectors.DefaultSelector() as sel:
        sel.register(p.stdout,selectors.EVENT_READ)
        if not sel.select(timeout):raise TimeoutError("no response")
    line=p.stdout.readline().strip()
    if not line:raise RuntimeError("process ended: "+p.stderr.read().strip()[:1000])
    return line
def sample_memory(p):
    # Let the process reach its next blocking read. Outside the timed phase.
    time.sleep(.015)
    return memory(p.pid)
def wait_ready(cmd,d,extra_env):
    env=dict(os.environ,PYTHONUNBUFFERED="1",LC_ALL="C",GUILE_AUTO_COMPILE="0")
    env.update(extra_env)
    start=time.perf_counter_ns()
    p=subprocess.Popen(cmd,cwd=d,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,bufsize=1,env=env)
    try:
        line=read_line(p)
        startup=(time.perf_counter_ns()-start)/1e9
        if line!="READY":raise RuntimeError("unexpected readiness: "+line)
        return p,startup
    except BaseException:
        if p.poll() is None:p.kill();p.wait()
        raise
def finish(p,last=None):
    if last is None:last=N-1
    p.stdin.write("1\n");p.stdin.flush()
    out,err=p.communicate(timeout=10)
    if p.returncode!=0 or str(last) not in out.split():
        raise RuntimeError(f"post-check: {p.returncode} {out} {err[:500]}")
def measure(cmd,d,extra_env):
    p,startup=wait_ready(cmd,d,extra_env)
    try:
        base=sample_memory(p);times={};errors={};phase_memory={}
        for i,k in enumerate(PHASES):
            start=time.perf_counter_ns()
            p.stdin.write(str(N if i==0 else 1)+"\n");p.stdin.flush()
            line=read_line(p)
            elapsed=(time.perf_counter_ns()-start)/1e9
            tag,value=line.split(maxsplit=1)
            if tag!=("RESULT" if k=="collection" else k.upper()):
                raise RuntimeError("unexpected marker "+line)
            phase_memory[k]=sample_memory(p)
            if value=="UNSUPPORTED":
                times[k]=None;errors[k]="unsupported by runtime"
                continue
            try:
                valid=math.isclose(float(value),EXPECTED[k],rel_tol=1e-8,abs_tol=1e-9) if k=="float" else int(value)==EXPECTED[k]
            except ValueError:valid=False
            times[k]=elapsed if valid else None
            if not valid: errors[k]=f"expected {EXPECTED[k]}, got {value}"
        loaded=phase_memory["collection"]
        finish(p)
        return dict(startup=startup,times=times,base=base,loaded=loaded,phase_memory=phase_memory,errors=errors)
    finally:
        if p.poll() is None:p.kill();p.wait()
def resident_map(pid):
    totals={}; name="[anonymous]"
    with open(f"/proc/{pid}/smaps") as f:
        for line in f:
            if "-" in line.split()[0] and line[0] in "0123456789abcdef":
                fields=line.strip().split(maxsplit=5)
                name=fields[5] if len(fields)>5 else "[anonymous]"
            elif line.startswith("Rss:"):
                totals[name]=totals.get(name,0)+int(line.split()[1])*1024
    return dict(sorted(totals.items(),key=lambda x:-x[1]))

def isolated_collection(cmd,d,extra_env,expected=None,last=None):
    if expected is None:expected=EXPECTED["collection"]
    p,startup=wait_ready(cmd,d,extra_env)
    try:
        base=sample_memory(p)
        base_map=resident_map(p.pid)
        if "2.5.12" in str(d):
            assert not any("libcrypto.so" in k for k in base_map),base_map
        p.stdin.write(str(N)+"\n");p.stdin.flush()
        result=read_line(p)
        if result!="RESULT "+str(expected):raise RuntimeError("wrong isolated collection result: "+result)
        loaded=sample_memory(p)
        loaded_map=resident_map(p.pid)
        finish(p,last)
        return dict(base=base,loaded=loaded,base_map=base_map,loaded_map=loaded_map)
    finally:
        if p.poll() is None:p.kill();p.wait()
def med(points,field,metric="rss"):
    return round(statistics.median(p[field][metric] for p in points))
def summarize(name,kind,points,compile_s):
    return dict(name=name,kind=kind,count=N,compile_s=compile_s,
        startup_s=statistics.median(p["startup"] for p in points),
        base=med(points,"base"),loaded=med(points,"loaded"),
        base_pss=med(points,"base","pss"),loaded_pss=med(points,"loaded","pss"),
        peak=med(points,"loaded","peak"),
        phase_rss={k:round(statistics.median(p["phase_memory"][k]["rss"] for p in points)) for k in PHASES},
        phase_peak={k:round(statistics.median(p["phase_memory"][k]["peak"] for p in points)) for k in PHASES},
        times={k:statistics.median(p["times"][k] for p in points) if all(p["times"][k] is not None for p in points) else None for k in PHASES},
        errors={k:v for p in points for k,v in p["errors"].items()})
print("BENCH_META "+json.dumps(dict(count=N,samples=args.samples,platform=platform.platform(),cpu=platform.processor(),expected=EXPECTED)),flush=True)
selected=[case for case in cases if not args.only or case[0] in args.only]
prepared=[]
# Interleave Lumino versions to limit time-of-run bias. Compile once per
# language; other implementations retain the identical previous workloads.
for name,kind,filename,src,build,run in selected:
    d=root/name.replace(" ","_");d.mkdir(exist_ok=True)
    env=variant_env.get(name,{})
    try:
        source_name="Lumino" if name in variant_env else name
        (d/filename).write_text(enhance(source_name,src),encoding="utf-8")
        if name in variant_env:
            version=subprocess.check_output([run[0],"--version"],text=True,timeout=10).strip()
            expected_version=name.split()[1]
            if not version.startswith("Lumino "+expected_version+" "):
                raise RuntimeError("wrong Lumino runtime: "+version)
            print("BENCH_VERSION "+json.dumps(dict(name=name,version=version)),flush=True)
            prepared.append((name,kind,d,src,run,env,[]))
            continue
        start=time.perf_counter()
        for cmd in build:
            res=subprocess.run(cmd,cwd=d,capture_output=True,text=True,timeout=240)
            if res.returncode:raise RuntimeError("build "+str(cmd)+": "+(res.stdout+res.stderr)[-1800:])
        compile_s=time.perf_counter()-start if build else None
        points=[measure(run,d,env) for _ in range(args.samples)]
        print("BENCH_RESULT "+json.dumps(summarize(name,kind,points,compile_s)),flush=True)
    except Exception as e:
        print("BENCH_ERROR "+json.dumps(dict(name=name,error=str(e))),flush=True)
failed=set()
for repeat in range(args.samples):
    for name,kind,d,src,run,env,points in (prepared if repeat%2==0 else list(reversed(prepared))):
        if name in failed:continue
        try:points.append(measure(run,d,env))
        except Exception as e:
            failed.add(name)
            print("BENCH_ERROR "+json.dumps(dict(name=name,error=str(e))),flush=True)
for name,kind,d,src,run,env,points in prepared:
    if name not in failed:print("BENCH_RESULT "+json.dumps(summarize(name,kind,points,None)),flush=True)
    # Isolated storage cost (no preceding arithmetic/function/string work).
    try:
        bare=d/"collection_only.lmno";bare.write_text(src,encoding="utf-8")
        samples=[isolated_collection([run[0],bare.name],d,env) for _ in range(args.samples)]
        base=med(samples,"base");loaded=med(samples,"loaded")
        print("RAM_MAP "+json.dumps(dict(name=name,base=samples[0]["base_map"],loaded=samples[0]["loaded_map"])),flush=True)
        print("RAM_ISOLATED "+json.dumps(dict(name=name,count=N,base=base,loaded=loaded,delta=round(statistics.median(p["loaded"]["rss"]-p["base"]["rss"] for p in samples)),peak=med(samples,"loaded","peak"),base_pss=med(samples,"base","pss"),loaded_pss=med(samples,"loaded","pss"))),flush=True)
        # A non-arithmetic sequence must use actual vector storage.
        irregular=d/"collection_irregular.lmno"
        irregular.write_text(src.replace("a.append(i)","a.append((i*17)%1000003)"),encoding="utf-8")
        expected=sum((i*17)%1000003 for i in range(N));last=((N-1)*17)%1000003
        points=[isolated_collection([run[0],irregular.name],d,env,expected,last) for _ in range(args.samples)]
        print("RAM_IRREGULAR "+json.dumps(dict(name=name,count=N,base=med(points,"base"),loaded=med(points,"loaded"),delta=round(statistics.median(p["loaded"]["rss"]-p["base"]["rss"] for p in points)),peak=med(points,"loaded","peak"))),flush=True)
    except Exception as e:
        failed.add(name)
        print("RAM_ERROR "+json.dumps(dict(name=name,error=str(e))),flush=True)
print("BENCH_COMPLETE",flush=True)
if failed:sys.exit(1)
