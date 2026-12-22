"""32-language general benchmark. Timing and RSS on Linux."""
from workloads import enhance
import math
import os, sys, json, statistics, subprocess, selectors, time, pathlib, shutil
N=200000
root=pathlib.Path("general-work").resolve(); root.mkdir(exist_ok=True)
lumino=pathlib.Path(sys.argv[1]).resolve()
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
public class Main{public static void main(String[] args)throws Exception{var r=new BufferedReader(new InputStreamReader(System.in));System.out.println("READY");int n=Integer.parseInt(r.readLine());long[] a=new long[n];for(int i=0;i<n;i++)a[i]=i;long s=0;for(long x:a)s+=x;System.out.println("RESULT "+s);r.readLine();System.out.println(a[n-1]);}}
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
void main(){writeln("READY");stdout.flush();auto n=readln().strip.to!int;auto a=new long[n];long s=0;foreach(i;0..n)a[i]=i;foreach(x;a)s+=x;writeln("RESULT ",s);stdout.flush();readln();writeln(a[$-1]);}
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
PHASES=("int","float","call","string","collection")
x=1; f=0.5
for i in range(N):
    x=(x*17+i)%1000003
    f=f*0.99999+(i%97)*0.00001
EXPECTED={"int":x,"float":f,"call":x,"string":sum(len("lumino"+str(i%1000)) for i in range(N)),"collection":N*(N-1)//2}
def rss(pid):
    with open(f"/proc/{pid}/smaps_rollup") as f:
        for l in f:
            if l.startswith("Rss:"): return int(l.split()[1])*1024
    raise RuntimeError("RSS not available")
def read_line(p, timeout=90):
    with selectors.DefaultSelector() as sel:
        sel.register(p.stdout,selectors.EVENT_READ)
        if not sel.select(timeout):raise TimeoutError("no response")
    line=p.stdout.readline().strip()
    if not line:raise RuntimeError("process ended: "+p.stderr.read().strip()[:1000])
    return line
def measure(cmd,d):
    env=dict(os.environ,PYTHONUNBUFFERED="1",LC_ALL="C",GUILE_AUTO_COMPILE="0")
    start=time.perf_counter_ns()
    p=subprocess.Popen(cmd,cwd=d,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,bufsize=1,env=env)
    try:
        line=read_line(p)
        startup=(time.perf_counter_ns()-start)/1e9
        if line!="READY":raise RuntimeError("unexpected readiness: "+line)
        base=rss(p.pid); times={}; errors={}
        for i,k in enumerate(PHASES):
            start=time.perf_counter_ns()
            p.stdin.write(str(N if i==0 else 1)+"\n");p.stdin.flush()
            line=read_line(p)
            elapsed=(time.perf_counter_ns()-start)/1e9
            tag,value=line.split(maxsplit=1)
            if tag!=("RESULT" if k=="collection" else k.upper()):
                raise RuntimeError("unexpected marker "+line)
            if value=="UNSUPPORTED":
                times[k]=None;errors[k]="unsupported by runtime"
                continue
            try:
                valid=math.isclose(float(value),EXPECTED[k],rel_tol=1e-8,abs_tol=1e-9) if k=="float" else int(value)==EXPECTED[k]
            except ValueError:valid=False
            times[k]=elapsed if valid else None
            if not valid: errors[k]=f"expected {EXPECTED[k]}, got {value}"
        loaded=rss(p.pid)
        p.stdin.write("1\n");p.stdin.flush()
        out,err=p.communicate(timeout=10)
        if p.returncode!=0 or str(N-1) not in out:raise RuntimeError(f"post-check: {p.returncode} {out} {err[:500]}")
        return dict(startup=startup,times=times,base=base,loaded=loaded,errors=errors)
    finally:
        if p.poll() is None:p.kill();p.wait()
for name,kind,filename,src,build,run in cases:
    if len(sys.argv)>2 and name not in sys.argv[2:]:continue
    d=root/name.replace(" ","_");d.mkdir(exist_ok=True)
    try:
        (d/filename).write_text(enhance(name,src),encoding="utf-8")
        start=time.perf_counter()
        for cmd in build:
            res=subprocess.run(cmd,cwd=d,capture_output=True,text=True,timeout=240)
            if res.returncode:raise RuntimeError("build "+str(cmd)+": "+(res.stdout+res.stderr)[-1800:])
        compile_s=time.perf_counter()-start if build else None
        points=[measure(run,d) for _ in range(3)]
        row=dict(name=name,kind=kind,count=N,compile_s=compile_s,startup_s=statistics.median(p["startup"] for p in points),base=round(statistics.median(p["base"] for p in points)),loaded=round(statistics.median(p["loaded"] for p in points)),times={k:statistics.median(p["times"][k] for p in points) if all(p["times"][k] is not None for p in points) else None for k in PHASES},errors={k:v for p in points for k,v in p["errors"].items()})
        print("BENCH_RESULT "+json.dumps(row),flush=True)
    except Exception as e:
        print("BENCH_ERROR "+json.dumps(dict(name=name,error=str(e))),flush=True)
print("BENCH_COMPLETE",flush=True)
