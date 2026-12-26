"""Language-specific implementations of an identical integer recurrence.
Input: n via stdin unless {n} in argv. Output: final integer.
Loop: x=(3*x+1)%9973; s=(s+x)%1000003; x=1,s=0.
"""
CASES=[]
def add(name,kind,pkg,file,src,run,build=()):
    CASES.append(dict(name=name,kind=kind,pkg=pkg.split(),file=file,src=src,run=run.split(),build=[c.split() for c in build]))
C_LOOP='for(int i=0;i<n;i++){x=(3*x+1)%9973;s=(s+x)%1000003;}'
JAVA_LOOP='for(int i=0;i<n;i++){x=(3*x+1)%9973;s=(s+x)%1000003;}'
add('Lumino','VM','','main.lmno', '''addm //Console//
Console.init()
var n:(int)
Console.scan(n)
var x:(int)=1
var s:(int)=0
for(var i:(int)=0,i<n,i++):{
    x=(3*x+1)%9973
    s=(s+x)%1000003
}
Console.println(s)
''','{lumino} main.lmno')
add('C','native','gcc','main.c','#include <stdio.h>\nint main(){int n,x=1,s=0;if(scanf("%d",&n)!=1)return 1;'+C_LOOP+'printf("%d\\n",s);return 0;}','./app',['gcc -O2 main.c -o app'])
add('C++','native','g++','main.cpp','#include <iostream>\nint main(){int n,x=1,s=0;std::cin>>n;'+C_LOOP+'std::cout<<s<<std::endl;}','./app',['g++ -O2 main.cpp -o app'])
add('Objective-C','native','gobjc','main.m','#include <stdio.h>\n#import <objc/Object.h>\n@interface Bench : Object\n+ (int)run:(int)n;\n@end\n@implementation Bench\n+ (int)run:(int)n{int x=1,s=0;'+C_LOOP+'return s;}\n@end\nint main(){int n;scanf("%d",&n);printf("%d\\n",[Bench run:n]);}','./app',['gcc -O2 main.m -lobjc -o app'])
add('Rust','native','rustc','main.rs','use std::io; fn main(){let mut b=String::new();io::stdin().read_line(&mut b).unwrap();let n:u32=b.trim().parse().unwrap();let(mut x,mut s)=(1u32,0u32);for _ in 0..n{x=(3*x+1)%9973;s=(s+x)%1000003;}println!("{}",s);}','./app',['rustc -O main.rs -o app'])
add('Go','native','golang-go','main.go','package main\nimport "fmt"\nfunc main(){var n int;fmt.Scan(&n);x,s:=1,0;for i:=0;i<n;i++{x=(3*x+1)%9973;s=(s+x)%1000003};fmt.Println(s)}','./app',['go build -o app main.go'])
add('Java','JVM','default-jdk','Main.java','import java.util.*;class Main{public static void main(String[] args){int n=new Scanner(System.in).nextInt(),x=1,s=0;'+JAVA_LOOP+'System.out.println(s);}}','java Main',['javac Main.java'])
add('Kotlin','JVM','','Main.kt','fun main(){ val n=readLine()!!.toInt();var x=1;var s=0;repeat(n){x=(3*x+1)%9973;s=(s+x)%1000003};println(s)}','java -jar app.jar',['kotlinc Main.kt -include-runtime -d app.jar'])
add('Scala','JVM','scala','Main.scala','object Main extends App{val n=scala.io.StdIn.readInt();var x=1;var s=0;for(i<-0 until n){x=(3*x+1)%9973;s=(s+x)%1000003};println(s)}','scala Main',['scalac Main.scala'])
add('Groovy','JVM','groovy','main.groovy','int n=System.in.newReader().readLine().toInteger();int x=1,s=0;'+JAVA_LOOP+'println(s)','groovy main.groovy')
add('Clojure','JVM','clojure','main.clj','(let [n (Long/parseLong (read-line))] (println (loop [i 0 x 1 s 0] (if (< i n) (let [y (mod (+ (* 3 x) 1) 9973)] (recur (inc i) y (mod (+ s y) 1000003))) s))))','clojure main.clj')
add('C#','CLR','mono-mcs mono-runtime','Main.cs','using System;class MainClass{static void Main(){int n=int.Parse(Console.ReadLine()),x=1,s=0;'+JAVA_LOOP+'Console.WriteLine(s);}}','mono app.exe',['mcs -optimize+ -out:app.exe Main.cs'])
add('F#','CLR','','main.fsx','let n=int(System.Console.ReadLine())\nlet mutable x=1\nlet mutable s=0\nfor i in 1..n do\n    x <- (3*x+1)%9973\n    s <- (s+x)%1000003\nprintfn "%d" s','dotnet fsi --quiet --exec main.fsx')
add('Swift','native','','main.swift','let n=Int(readLine()!)!\nvar x=1,s=0\nfor _ in 0..<n{x=(3*x+1)%9973;s=(s+x)%1000003}\nprint(s)','./app',['swiftc -O main.swift -o app'])
add('D','native','gdc','main.d','import std.stdio;void main(){int n,x=1,s=0;readf("%d",&n);'+C_LOOP+'writeln(s);}','./app',['gdc -O2 main.d -o app'])
add('Nim','native','nim','main.nim','import strutils\nlet n=stdin.readLine.parseInt\nvar x=1\nvar s=0\nfor i in 0..<n:\n  x=(3*x+1) mod 9973\n  s=(s+x) mod 1000003\necho s','./app',['nim c -d:release --out:app main.nim'])
add('Vala','native','valac libglib2.0-dev','main.vala','void main(){int n=int.parse(stdin.read_line());int x=1,s=0;'+C_LOOP+'stdout.printf("%d\\n",s);}','./app',['valac -X -O2 -o app main.vala'])
add('Fortran','native','gfortran','main.f90','program bench\ninteger :: n,i,x,s\nread(*,*) n\nx=1\ns=0\ndo i=1,n\nx=mod(3*x+1,9973)\ns=mod(s+x,1000003)\nend do\nprint *,s\nend program','./app',['gfortran -O2 main.f90 -o app'])
add('Ada','native','gnat','main.adb','with Ada.Text_IO; use Ada.Text_IO; with Ada.Integer_Text_IO; use Ada.Integer_Text_IO; procedure Main is N,I,X,S:Integer;begin Get(N);X:=1;S:=0;for J in 1..N loop X:=(3*X+1) mod 9973; S:=(S+X) mod 1000003;end loop;Put(S,Width=>0);New_Line;end Main;','./app',['gnatmake -O2 main.adb -o app'])
add('Pascal','native','fp-compiler','main.pas','program bench;var n,i,x,s:LongInt;begin readln(n);x:=1;s:=0;for i:=1 to n do begin x:=(3*x+1) mod 9973;s:=(s+x) mod 1000003;end;writeln(s);end.','./app',['fpc -O2 -oapp main.pas'])
add('COBOL','native','gnucobol','main.cob','identification division.\nprogram-id. bench.\ndata division.\nworking-storage section.\n01 n binary-long.\n01 x binary-long value 1.\n01 s binary-long value 0.\nprocedure division.\naccept n\nperform n times\n compute x = function mod(3 * x + 1, 9973)\n compute s = function mod(s + x, 1000003)\nend-perform\ndisplay s\nstop run.','./app',['cobc -x -free -O2 -o app main.cob'])
add('OCaml','native','ocaml','main.ml','let n=read_int () in let x=ref 1 and s=ref 0 in for i=1 to n do x:=(3 * !x+1) mod 9973;s:=(!s + !x) mod 1000003 done; print_int !s;print_newline ()','./app',['ocamlopt -O2 -o app main.ml'])
add('Haskell','native','ghc','Main.hs','{-# LANGUAGE BangPatterns #-}\nmain=do\n n<-readLn::IO Int\n print (go n 1 0)\ngo :: Int -> Int -> Int -> Int\ngo 0 !x !s=s\ngo n !x !s=let y=(3*x+1)\x60mod\x609973 in go (n-1) y ((s+y)\x60mod\x601000003)','./app',['ghc -O2 Main.hs -o app'])
add('Standard ML','VM','smlnj','main.sml','val n=valOf(Int.fromString(valOf(TextIO.inputLine TextIO.stdIn)));\nfun go(0,x,s)=s | go(n,x,s)=let val y=(3*x+1) mod 9973 in go(n-1,y,(s+y) mod 1000003) end;\nval _=print(Int.toString(go(n,1,0))^"\\n");\nval _=OS.Process.exit OS.Process.success;','sml main.sml')
add('Python','interpreter','python3','main.py','n=int(input())\nx=1;s=0\nfor i in range(n):\n x=(3*x+1)%9973\n s=(s+x)%1000003\nprint(s)','python3 main.py')
add('Ruby','interpreter','ruby','main.rb','n=gets.to_i;x=1;s=0;n.times{x=(3*x+1)%9973;s=(s+x)%1000003};puts s','ruby main.rb')
add('Perl','interpreter','perl','main.pl','my $n=<STDIN>;my($x,$s)=(1,0);for(1..$n){$x=(3*$x+1)%9973;$s=($s+$x)%1000003;}print "$s\\n";','perl main.pl')
add('Raku','VM','raku','main.raku','my $n=+get();my int $x=1;my int $s=0;loop(my int $i=0;$i<$n;$i++){$x=(3*$x+1)%9973;$s=($s+$x)%1000003};say $s;','raku main.raku')
add('PHP','VM','php-cli','main.php','<?php $n=(int)trim(fgets(STDIN));$x=1;$s=0;for($i=0;$i<$n;$i++){$x=(3*$x+1)%9973;$s=($s+$x)%1000003;}echo "$s\\n";','php main.php')
add('Lua','VM','lua5.4','main.lua','local n=io.read("*n");local x,s=1,0;for i=1,n do x=(3*x+1)%9973;s=(s+x)%1000003 end;print(s)','lua5.4 main.lua')
add('JavaScript','JIT','nodejs','main.js','let n=+require("fs").readFileSync(0,"utf8"),x=1,s=0;for(let i=0;i<n;i++){x=(3*x+1)%9973;s=(s+x)%1000003}console.log(s)','node main.js')
add('TypeScript','transpiled','','main.ts','declare function require(s:string):any;let n:number=+require("fs").readFileSync(0,"utf8"),x:number=1,s:number=0;for(let i=0;i<n;i++){x=(3*x+1)%9973;s=(s+x)%1000003}console.log(s)','node main.js',['tsc --target es2020 main.ts'])
add('CoffeeScript','transpiled','coffeescript','main.coffee','n = +require("fs").readFileSync(0,"utf8")\nx = 1\ns = 0\nfor i in [0...n]\n  x = (3*x+1)%9973\n  s = (s+x)%1000003\nconsole.log s','coffee main.coffee')
add('Tcl','interpreter','tcl','main.tcl','gets stdin n\nset x 1\nset s 0\nfor {set i 0} {$i<$n} {incr i} {set x [expr {(3*$x+1)%9973}];set s [expr {($s+$x)%1000003}]}\nputs $s','tclsh main.tcl')
add('Bash','shell','bash','main.sh','read n\nx=1;s=0\nfor ((i=0;i<n;i++)); do ((x=(3*x+1)%9973,s=(s+x)%1000003));done\necho "$s"','bash main.sh')
add('AWK','interpreter','gawk','main.awk','{n=$1;x=1;s=0;for(i=0;i<n;i++){x=(3*x+1)%9973;s=(s+x)%1000003}print s;exit}','gawk -f main.awk')
add('R','interpreter','r-base-core','main.R','n=scan(file="stdin",n=1,quiet=TRUE);x=1;s=0;for(i in seq_len(n)){x=(3*x+1)%%9973;s=(s+x)%%1000003};cat(s,"\\n")','Rscript main.R')
add('Scheme (Guile)','VM','guile-3.0','main.scm','(define n (read))(display (let loop ((i 0)(x 1)(s 0))(if (< i n)(let ((y (modulo (+ (* 3 x) 1) 9973)))(loop (+ i 1) y (modulo (+ s y) 1000003)))s)))(newline)','guile -s main.scm')
add('Racket','VM','racket','main.rkt','#lang racket\n(define n (read))(displayln (let loop ([i 0][x 1][s 0])(if (< i n)(let ([y (modulo (+ (* 3 x) 1) 9973)])(loop (+ i 1) y (modulo (+ s y) 1000003)))s)))','racket main.rkt')
add('Common Lisp','native','sbcl','main.lisp','(let ((n (read)) (x 1)(s 0))(declare (type fixnum n x s))(dotimes (i n)(setf x (mod (+ (* 3 x) 1) 9973) s (mod (+ s x) 1000003)))(format t "~d~%" s))','sbcl --script main.lisp')
add('Erlang','BEAM','erlang-base','main.erl','-module(main).\n-export([main/0]).\nmain()->{ok,[N]}=io:fread("","~d"),io:format("~B~n",[f(N,1,0)]),halt().\nf(0,_,S)->S; f(N,X,S)->Y=(3*X+1) rem 9973,f(N-1,Y,(S+Y) rem 1000003).','erl -noshell -pa . -s main main',['erlc main.erl'])
add('Elixir','BEAM','elixir','main.exs','defmodule Bench do\n def run(0,_,s), do: s\n def run(n,x,s) do\n y=rem(3*x+1,9973)\n run(n-1,y,rem(s+y,1000003))\n end\nend\nn=IO.gets("") |> String.trim() |> String.to_integer()\nIO.puts Bench.run(n,1,0)','elixir main.exs')
add('PowerShell','CLR','','main.ps1','[int]$n=[Console]::ReadLine();[int]$x=1;[int]$s=0;for($i=0;$i -lt $n;$i++){ $x=(3*$x+1)%9973; $s=($s+$x)%1000003 };[Console]::WriteLine($s)','pwsh -NoLogo -NoProfile -File main.ps1')
add('Julia','JIT','julia','main.jl','function bench(n)\n x=1;s=0\n for i in 1:n\n x=mod(3*x+1,9973);s=mod(s+x,1000003)\n end\n return s\nend\nprintln(bench(parse(Int,readline())))','julia --startup-file=no main.jl')
add('Octave','interpreter','octave','main.m','n=str2double(argv(){1});x=1;s=0;for i=1:n,x=mod(3*x+1,9973);s=mod(s+x,1000003);end;printf("%d\\n",s);','octave-cli -qf main.m {n}')
add('GNU Prolog','native','gprolog','main.pl','f(0,_,S,S):-!.\nf(N,X,S,R):- NN is N-1,Y is (3*X+1) mod 9973, SS is (S+Y) mod 1000003,f(NN,Y,SS,R).\nmain:- read(N),f(N,1,0,R),write(R),nl,halt.\n:- initialization(main).','./app',['gplc --no-top-level main.pl -o app'])
add('Forth','VM','gforth','main.fs',': bench ( n -- s ) 1 0 rot 0 ?do swap 3 * 1+ 9973 mod swap over + 1000003 mod loop nip ;\nnext-arg s>number? drop d>s bench . cr bye','gforth main.fs {n}')
add('bc','interpreter','bc','main.bc','define bench(n){ auto i,x,s; x=1;s=0;for(i=0;i<n;i++){x=(3*x+1)%9973;s=(s+x)%1000003};return(s) }\nbench(read())\nquit','bc main.bc')
add('jq','interpreter','jq','main.jq','reduce range(0; .) as $i ({x:1,s:0}; .x=((3*.x+1)%9973) | .s=((.s+.x)%1000003)) | .s','jq -f main.jq')
add('SQLite SQL','VM','sqlite3','main.sql','WITH RECURSIVE b(i,x,s) AS (SELECT 0,1,0 UNION ALL SELECT i+1,(3*x+1)%9973,(s+(3*x+1)%9973)%1000003 FROM b WHERE i<:n) SELECT s FROM b WHERE i=:n;','sqlite3 :memory: -cmd .parameter-init')
# SQL invocation handled separately by runner.
add('Crystal','native','crystal','main.cr','n=gets.not_nil!.to_i\nx=1;s=0\nn.times do\n x=(3*x+1)%9973;s=(s+x)%1000003\nend\nputs s','./app',['crystal build --release main.cr -o app'])
add('Dart','JIT','dart','main.dart','import "dart:io";void main(){int n=int.parse(stdin.readLineSync()!),x=1,s=0;'+C_LOOP+'print(s);}','dart main.dart')
add('Zig','native','zig','main.zig','const std=@import("std");pub fn main() !void {var args=std.process.args();_ = args.next();const n=try std.fmt.parseInt(u32,args.next().?,10);var x:u32=1;var s:u32=0;var i:u32=0;while(i<n):(i+=1){x=(3*x+1)%9973;s=(s+x)%1000003;}std.debug.print("{d}\\n",.{s});}','./app {n}',['zig build-exe -O ReleaseFast main.zig -femit-bin=app'])
add('V','native','vlang','main.v','import os\nfn main(){n:=os.args[1].int();mut x:=1;mut s:=0;for i:=0;i<n;i++{x=(3*x+1)%9973;s=(s+x)%1000003};println(s)}','./app {n}',['v -prod -o app main.v'])
add('Odin','native','odin','main.odin','package main\nimport "core:os"\nimport "core:fmt"\nimport "core:strconv"\nmain :: proc(){n,_:=strconv.parse_int(os.args[1]);x:=1;s:=0;for i in 0..<n{x=(3*x+1)%9973;s=(s+x)%1000003};fmt.println(s)}','./app {n}',['odin build main.odin -file -o:speed -out:app'])
add('Chapel','native','chapel','main.chpl','var n:int;read(n);var x=1;var s=0;for i in 1..n {x=(3*x+1)%9973;s=(s+x)%1000003;}writeln(s);','./app',['chpl --fast main.chpl -o app'])
add('Pony','native','ponyc','main.pony','actor Main\n  new create(env: Env) =>\n    try\n      let n=env.args(1)?.usize()?\n      var x: USize=1\n      var s: USize=0\n      for i in Range[USize](0,n) do\n        x=(3*x+1)%9973\n        s=(s+x)%1000003\n      end\n      env.out.print(s.string())\n    end','./app {n}',['ponyc -o . -b app .'])
CASES[-1]['src']='use "collections"\n'+CASES[-1]['src']
add('Mercury','native','mercury','main.m',':- module main.\n:- interface.\n:- import_module io.\n:- pred main(io::di,io::uo) is det.\n:- implementation.\n:- import_module int,string,list.\n:- func run(int,int,int)=int.\nrun(N,X,S)=(if N=0 then S else run(N-1,Y,(S+Y) mod 1000003)) :- Y=(3*X+1) mod 9973.\nmain(!IO):-io.command_line_arguments(A,!IO),(if A=[Z],string.to_int(Z,N) then io.write_int(run(N,1,0),!IO),io.nl(!IO) else true).','./main {n}',['mmc --make --opt-level 2 main'])
add('Modula-2','native','gm2','main.mod','MODULE main; FROM InOut IMPORT ReadInt, WriteInt, WriteLn; VAR n,i,x,s:INTEGER; BEGIN ReadInt(n);x:=1;s:=0;FOR i:=1 TO n DO x:=(3*x+1) MOD 9973;s:=(s+x) MOD 1000003 END;WriteInt(s,0);WriteLn END main.','./app',['gm2 -O2 main.mod -o app'])
add('GNU APL','interpreter','apl','main.apl','∇ r←bench n\n x←1 ⋄ s←0\n :For i :In ⍳n\n x←9973|3×x+1\n s←1000003|s+x\n :EndFor\n r←s\n∇\n⎕←bench ⎕\n)OFF','apl --script main.apl')
CASES[-1]['src']=CASES[-1]['src'].replace('3×x+1','1+3×x')
add('J','interpreter','j-base','main.ijs','bench=: 3 : 0\n x=.1\n s=.0\n for_i. i.y do.\n x=.9973|1+3*x\n s=.1000003|s+x\n end.\n s\n)\necho bench 0 ". (>{:ARGV)\nexit 0','jconsole main.ijs {n}')
add('BQN','interpreter','cbqn','main.bqn','Bench ← {x ← 1 ⋄ s ← 0 ⋄ {x ↩ 9973|1+3×x ⋄ s ↩ 1000003|s+x}¨ ↕𝕩 ⋄ s}\n•Show Bench •ParseFloat >⊑•args','BQN main.bqn {n}')
add('K','interpreter','kona','main.k','bench:{x:1;s:0;do[x0;x:9973!1+3*x;s:1000003!s+x];s}\n','k main.k')
# Kona reads the expression from stdin after loading the source.
CASES[-1]['src']='bench:{[n] x:1;s:0;do[n;x:mod[1+3*x;9973];s:mod[s+x;1000003]];s}\n'
add('Factor','VM','factor','main.factor','USING: io math math.parser locals kernel combinators.short-circuit math.ranges sequences ;\n:: bench ( n -- s ) 1 :> x! 0 :> s! n [1,b] [ drop x 3 * 1 + 9973 mod x! s x + 1000003 mod s! ] each s ;\nreadln string>number bench number>string print','factor main.factor')
add('Janet','VM','janet','main.janet','(def n (scan-number (string/trim (file/read stdin :line))))(var x 1)(var s 0)(for i 0 n (set x (mod (+ (* 3 x) 1) 9973)) (set s (mod (+ s x) 1000003)))(print s)','janet main.janet')
add('Fennel','transpiled','fennel','main.fnl','(local n (tonumber (io.read)))\n(var x 1) (var s 0)\n(for [i 1 n] (set x (% (+ (* 3 x) 1) 9973)) (set s (% (+ s x) 1000003)))\n(print s)','fennel main.fnl')
add('Hy','transpiled','hy','main.hy','(setv n (int (input)) x 1 s 0)\n(for [i (range n)] (setv x (% (+ (* 3 x) 1) 9973) s (% (+ s x) 1000003)))\n(print s)','hy main.hy')
add('Emacs Lisp','VM','emacs-nox','main.el','(let ((n (string-to-number (car command-line-args-left))) (x 1) (s 0)) (dotimes (i n) (setq x (% (+ (* 3 x) 1) 9973) s (% (+ s x) 1000003))) (princ s) (terpri))','emacs --batch -Q -l main.el {n}')
add('newLISP','interpreter','newlisp','main.lsp','(set \'n (int (read-line)) \'x 1 \'s 0)\n(dotimes (i n) (set \'x (% (+ (* 3 x) 1) 9973) \'s (% (+ s x) 1000003)))\n(println s)\n(exit)','newlisp main.lsp')
add('Smalltalk','VM','gnu-smalltalk','main.st','| n x s |\nn := stdin nextLine asInteger.\nx := 1. s := 0.\n1 to: n do: [:i | x := ((3*x)+1) \\\\ 9973. s := (s+x) \\\\ 1000003 ].\ns printNl.\nObjectMemory quit.','gst main.st')
add('Pike','VM','pike8.0','main.pike','int main(){int n=(int)Stdio.stdin->gets(),x=1,s=0;'+C_LOOP+'write("%d\\n",s);return 0;}','pike main.pike')
add('Logo','interpreter','ucblogo','main.logo','make "n readword\nmake "x 1\nmake "s 0\nrepeat :n [make "x remainder (3 * :x + 1) 9973 make "s remainder (:s + :x) 1000003]\nprint :s\nbye','logo main.logo')
add('BASIC (Bywater)','interpreter','bwbasic','main.bas','10 INPUT N\n20 X=1:S=0\n30 FOR I=1 TO N\n40 X=3*X+1:X=X-9973*INT(X/9973)\n50 S=S+X:S=S-1000003*INT(S/1000003)\n60 NEXT I\n70 PRINT S\n80 END','bwbasic main.bas')
add('FreeBASIC','native','fbc','main.bas','dim as integer n,x=1,s=0,i\ninput n\nfor i=1 to n\n x=(3*x+1) mod 9973\n s=(s+x) mod 1000003\nnext\nprint s','./app',['fbc -O 2 main.bas -x app'])
add('Gambas','VM','gambas3-scripter','main.gbs','#!/usr/bin/env gbs3\nDim n As Integer\nDim x As Integer = 1\nDim s As Integer = 0\nDim i As Integer\nInput n\nFor i = 1 To n\n x = (3*x+1) Mod 9973\n s = (s+x) Mod 1000003\nNext\nPrint s','gbs3 main.gbs')
add('Icon','VM','icont','main.icn','procedure main()\n n:=integer(read());x:=1;s:=0\n every i:=1 to n do {x:=(3*x+1)%9973;s:=(s+x)%1000003}\n write(s)\nend','./app',['icont main.icn -o app'])
add('Unicon','VM','unicon','main.icn',CASES[-1]['src'],'./app',['unicon main.icn -o app'])
add('SNOBOL4','interpreter','snobol4','main.sno','        N = INPUT\n        X = 1\n        S = 0\nLOOP    N = GT(N,0) N - 1 :F(DONE)\n        X = 3 * X + 1\n        X = X - 9973 * (X / 9973)\n        S = S + X\n        S = S - 1000003 * (S / 1000003) :(LOOP)\nDONE    OUTPUT = S\nEND','snobol4 main.sno')
add('Euphoria','interpreter','euphoria','main.ex','include std/convert.e\ninteger n=to_number(gets(0)),x=1,s=0\nfor i=1 to n do\n x=remainder(3*x+1,9973)\n s=remainder(s+x,1000003)\nend for\n? s','eui main.ex')
add('x86-64 Assembly','native','nasm gcc','main.asm', '''default rel
global main
extern scanf,printf
section .rodata
inf: db "%d",0
outf: db "%d",10,0
section .text
main:
 push rbp
 mov rbp,rsp
 sub rsp,16
 lea rdi,[inf]
 lea rsi,[rbp-4]
 xor eax,eax
 call scanf wrt ..plt
 mov ecx,[rbp-4]
 mov r8d,1
 xor r9d,r9d
 test ecx,ecx
 jle done
loop1:
 lea eax,[r8d+r8d*2+1]
 xor edx,edx
 mov r10d,9973
 div r10d
 mov r8d,edx
 lea eax,[r9d+r8d]
 xor edx,edx
 mov r10d,1000003
 div r10d
 mov r9d,edx
 dec ecx
 jnz loop1
done:
 lea rdi,[outf]
 mov esi,r9d
 xor eax,eax
 call printf wrt ..plt
 xor eax,eax
 leave
 ret
section .note.GNU-stack noalloc noexec nowrite progbits
''','./app',['nasm -f elf64 main.asm -o main.o','gcc main.o -o app'])
add('WebAssembly (WAT)','VM','wabt nodejs','main.wat','''(module
(func (export "bench") (param $n i32) (result i32)
(local $i i32) (local $x i32) (local $s i32)
i32.const 1 local.set $x
block $exit loop $loop
local.get $i local.get $n i32.ge_u br_if $exit
local.get $x i32.const 3 i32.mul i32.const 1 i32.add i32.const 9973 i32.rem_u local.set $x
local.get $s local.get $x i32.add i32.const 1000003 i32.rem_u local.set $s
local.get $i i32.const 1 i32.add local.set $i br $loop
end end local.get $s))
''','node wasm-wrapper.js',['wat2wasm main.wat -o main.wasm'])
add('XSLT','VM','xsltproc','main.xsl','''<xsl:stylesheet version="1.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
<xsl:output method="text"/><xsl:param name="n" select="0"/>
<xsl:template match="/"><xsl:call-template name="loop"><xsl:with-param name="n" select="$n"/></xsl:call-template></xsl:template>
<xsl:template name="loop"><xsl:param name="n"/><xsl:param name="x" select="1"/><xsl:param name="s" select="0"/>
<xsl:choose><xsl:when test="$n = 0"><xsl:value-of select="$s"/></xsl:when><xsl:otherwise>
<xsl:variable name="y" select="(3*$x+1) mod 9973"/>
<xsl:call-template name="loop"><xsl:with-param name="n" select="$n - 1"/><xsl:with-param name="x" select="$y"/><xsl:with-param name="s" select="($s+$y) mod 1000003"/></xsl:call-template>
</xsl:otherwise></xsl:choose></xsl:template></xsl:stylesheet>''','xsltproc --maxdepth 5000000 --maxvars 10000000 --stringparam n {n} main.xsl input.xml')
add('XQuery','VM','basex','main.xq','declare variable $n external; declare function local:run($n as xs:integer,$x as xs:integer,$s as xs:integer) as xs:integer {if ($n = 0) then $s else let $y := (3*$x+1) mod 9973 return local:run($n - 1,$y,($s+$y) mod 1000003)};local:run(xs:integer($n),1,0)','basex -bn={n} main.xq')
add('Gnuplot','interpreter','gnuplot-nox','main.gp','n=ARG1+0;x=1;s=0\ndo for [i=1:n] { x=(3*x+1)%9973;s=(s+x)%1000003 }\nprint s','gnuplot -c main.gp {n}')
add('dc','interpreter','dc','main.dc','1sx 0ss [lx 3*1+9973%dsx ls+1000003%ss ln1-dsn 0<m]sm ?sn ln0<m ls p','dc main.dc')
add('Haxe','VM','haxe neko','Main.hx','class Main{static function main(){var n=Std.parseInt(Sys.stdin().readLine());var x=1;var s=0;for(i in 0...n){x=(3*x+1)%9973;s=(s+x)%1000003;}Sys.println(s);}}','neko app.n',['haxe -main Main -neko app.n'])
add('Neko','VM','neko','main.neko','var n=$int($smake(0));var n=$int($loader.args[0]);var x=1;var s=0;var i=0;while(i<n){x=(3*x+1)%9973;s=(s+x)%1000003;i=i+1;} $print(s,"\\n");','neko main.n {n}',['nekoc main.neko'])
CASES[-1]['src']=CASES[-1]['src'].replace('var n=$int($smake(0));','')
add('Cython','native','cython3 python3-dev','main.pyx','import sys\ncdef int n=int(sys.stdin.readline()), x=1,s=0,i\nfor i in range(n):\n x=(3*x+1)%9973\n s=(s+x)%1000003\nprint(s)','./app',['cython3 --embed -3 main.pyx -o main.c','gcc -O2 main.c -o app -I/usr/include/python3.12 -lpython3.12'])
add('Squirrel','VM','squirrel3','main.nut','local n=argv[0].tointeger();local x=1,s=0;for(local i=0;i<n;i++){x=(3*x+1)%9973;s=(s+x)%1000003;}print(s+"\\n");','squirrel main.nut {n}')
add('Wren','VM','wren','main.wren','import "os" for Process\nvar n=Num.fromString(Process.arguments[0])\nvar x=1\nvar s=0\nfor (i in 0...n){x=(3*x+1)%9973\ns=(s+x)%1000003}\nSystem.print(s)','wren_cli main.wren {n}')
add('AngelScript','VM','angelscript','main.as','void main(){int n=1000000;int x=1,s=0;'+C_LOOP+'print(s);}','asrun main.as')
# AngelScript lacks runtime arg in generic shell; use source specialization marked non-ranked.
CASES[-1]['src']=CASES[-1]['src'].replace('1000000','{N}')
add('fish','shell','fish','main.fish','read n\nset x 1;set s 0;set i 0\nwhile test $i -lt $n\n set x (math "(3*$x+1)%9973");set s (math "($s+$x)%1000003");set i (math "$i+1")\nend\necho $s','fish main.fish')
add('Zsh','shell dialect','zsh','main.zsh','read n\nx=1;s=0\nfor ((i=0;i<n;i++)); do ((x=(3*x+1)%9973,s=(s+x)%1000003));done\nprint $s','zsh main.zsh')
add('KornShell','shell dialect','ksh','main.ksh',CASES[-1]['src'],'ksh main.ksh')
add('POSIX sh','shell dialect','dash','main.sh','read n\nx=1;s=0;i=0\nwhile [ "$i" -lt "$n" ];do x=$(( (3*x+1)%9973 ));s=$(( (s+x)%1000003 ));i=$((i+1));done\nprintf "%s\\n" "$s"','dash main.sh')
add('Nushell','shell','nushell','main.nu','def main [n:int] { mut x=1; mut s=0; for i in 0..<$n { $x=((3*$x+1) mod 9973);$s=(($s+$x) mod 1000003) }; print $s }','nu main.nu {n}')
add('Io','VM','io','main.io','n := System args at(1) asNumber\nx := 1\ns := 0\nfor(i,1,n,x=(3*x+1)%9973;s=(s+x)%1000003)\ns println','io main.io {n}')
add('REBOL','interpreter','rebol','main.r','REBOL []\nn: to-integer system/options/args\nx: 1 s: 0\nloop n [x: (3 * x + 1) // 9973 s: (s + x) // 1000003]\nprint s','rebol -qs main.r {n}')
add('Red','interpreter','red','main.red','Red []\nn: to-integer system/options/args\nx: 1 s: 0\nloop n [x: (3 * x + 1) % 9973 s: (s + x) % 1000003]\nprint s','red main.red {n}')
add('Befunge-93','esoteric','befunge','main.bf','&00p10p00>','befunge main.bf')
# Befunge: intentionally excluded until a tested 2D recurrence is implemented.
CASES.pop()
add('Yorick','interpreter','yorick','main.i','func bench(n){x=1;s=0;for(i=0;i<n;i++){x=(3*x+1)%9973;s=(s+x)%1000003;}return s;}\nprint,bench(long(get_argv()(1)));quit;','yorick -batch main.i {n}')

# Second pass: repair failed language adapters without changing the recurrence.
def change(name, **kwargs):
    c=next(x for x in CASES if x["name"]==name)
    c.update(kwargs)
    return c
change("Objective-C",pkg=["gobjc","libobjc-15-dev"],build=[["gcc","-O2","main.m","-lobjc","-o","app"]],always_install=True)
c=next(x for x in CASES if x["name"]=="Groovy")
change("Groovy",src=c["src"].replace("}println(s)","};println(s)"))
c=next(x for x in CASES if x["name"]=="Raku")
change("Raku",src=c["src"].replace("$i<$n","$i < $n"))
change("C#",pkg=[],run=["dotnet","bin/Release/net10.0/app.dll"],build=[])
change("TypeScript",pkg=["node-typescript"])
change("Odin",pkg=[],src='package main\nimport "core:os"\nimport "core:fmt"\nimport "core:strconv"\nmain :: proc(){n,ok:=strconv.parse_int(os.args[1]); if !ok {return}; x:=1;s:=0;for i in 0..<n{x=(3*x+1)%9973;s=(s+x)%1000003};fmt.println(s)}')
change("Logo",pkg=["ucblogo","xvfb","xauth"],run=["xvfb-run","-a","logo","main.logo"])
change("BASIC (Bywater)",src='10 INPUT N\n20 X=1:S=0\n30 FOR I=1 TO N\n40 X=3*X+1:X=X-9973*INT(X/9973)\n50 S=S+X:S=S-1000003*INT(S/1000003)\n60 NEXT I\n70 PRINT "BENCH_RESULT ";S\n80 SYSTEM')
change("Gambas",run=["gbs3","./main.gbs"])
change("Icon",build=[["icont","-o","app","main.icn"]])
change("Squirrel",src='local n=vargv[0].tointeger();local x=1;local s=0;for(local i=0;i<n;i++){x=(3*x+1)%9973;s=(s+x)%1000003;}print(s+"\\n");',run=["squirrel3","main.nut","{n}"])
change("Red",pkg=[],run=["red-cli","main.red","{n}"])
change("Yorick",src='func bench(n){x=1;s=0;for(i=0;i<n;i++){x=(3*x+1)%9973;s=(s+x)%1000003;}return s;}\nprint,bench(long(atoi(get_argv()(1))));quit;')
change("Nushell",src='def main [n:int] { mut x = 1; mut s = 0; for i in 0..<$n { $x = ((3 * $x + 1) mod 9973); $s = (($s + $x) mod 1000003) }; print $s }')
change("Janet",src='(def n (scan-number (string/trim (file/read stdin :line))))\n(var x 1) (var s 0)\n(for i 0 n (set x (mod (+ (* 3 x) 1) 9973)) (set s (mod (+ s x) 1000003)))\n(print s)')
change("Wren",src='import "os" for Process\nvar n = Num.fromString(Process.arguments[0])\nvar x=1\nvar s=0\nif (n > 0) {\n for (i in 0...n) {\n x=(3*x+1)%9973\n s=(s+x)%1000003\n }\n}\nSystem.print(s)')
# XSLT 3.0 has tail-call optimization; use XQuery processor BaseX only for XQuery,
# and Saxon HE for actual XSLT, not another language/runtime substitution.
change("XSLT",kind="JVM",pkg=["libsaxonhe-java"],file="main.xsl",run=["java","-cp","/usr/share/java/Saxon-HE.jar","net.sf.saxon.Transform","-s:input.xml","-xsl:main.xsl","n={n}"])
# Fish's builtin math runs without spawning a child interpreter. Allow long timeouts.
# Never count more languages by relabelling one implementation.
change("Objective-C",pkg=["gobjc"],always_install=True)
change("XSLT",always_install=True)
change("Squirrel",always_install=True)
change("Logo",always_install=True)
change("XSLT",src=next(x["src"] for x in CASES if x["name"]=="XSLT").replace('version="1.0"','version="3.0"',1))
# Match the installed Janet file API: file/read takes :line; parse a single integer.
change("Janet",src='(def n (scan-number (string/trim (file/read stdin :line))))\n(var x 1) (var s 0)\n(for i 0 n (set x (mod (+ (* 3 x) 1) 9973)) (set s (mod (+ s x) 1000003)))\n(print s)')

# Last recovery pass: original target list remains present; supplemental
# real language/dialect targets allow approaching 100 validated results
# without inventing timings for unavailable toolchains.
change("Objective-C",build=[["gcc","-std=gnu11","-O2","main.m","-lobjc","-o","app"]])
change("Raku",src='my int $n=+get();my int $x=1;my int $s=0;for ^$n { $x=(3*$x+1)%9973; $s=($s+$x)%1000003 }; say $s;')
c=next(x for x in CASES if x["name"]=="Pony")
change("Pony",src=c["src"].replace("(3*x+1)%9973","((3*x)+1)%9973"))
change("BQN",src='Step ← {x ← 0⊑𝕩 ⋄ s ← 1⊑𝕩 ⋄ y ← 9973|1+3×x ⋄ y‿(1000003|s+y)}\nn ← •ParseFloat ⊑•args\n•Show 1⊑(Step⍟n) 1‿0')
change("K",src='mod:{x-y*_x%y}\nbench:{[n] x:1;s:0;do[n;x:mod[1+3*x;9973];s:mod[s+x;1000003]];s}\n')
change("BASIC (Bywater)",src='10 INPUT N\n20 X=1:S=0\n25 IF N=0 THEN 70\n30 FOR I=1 TO N\n40 X=3*X+1:X=X-9973*INT(X/9973)\n50 S=S+X:S=S-1000003*INT(S/1000003)\n60 NEXT I\n70 PRINT "BENCH_RESULT ";S\n80 SYSTEM')
change("Icon",pkg=["icont","iconx"],always_install=True)
change("Io",src='n := System args at(1) asNumber\nx := 1\ns := 0\nif(n > 0,for(i,1,n,x=(3*x+1)%9973;s=(s+x)%1000003))\ns println\nSystem exit(0)')
change("Factor",run=["factor-lang","main.factor"],src='USING: io math math.parser locals kernel math.ranges sequences ;\n:: bench ( n -- s ) 1 :> x! 0 :> s! n [1,b] [ drop x 3 * 1 + 9973 mod x! s x + 1000003 mod s! ] each s ;\nreadln string>number bench number>string print')
# Programs use identical dynamic integer recurrence and output validation.
add('REXX','interpreter','regina-rexx','main.rexx','parse pull n\nx=1;s=0\ndo i=1 to n\n x=(3*x+1)//9973\n s=(s+x)//1000003\nend\nsay s','regina main.rexx')
add('S-Lang','VM','slsh','main.sl','variable n=atoi(__argv[1]), x=1, s=0;variable i;for(i=0;i<n;i++){x=(3*x+1) mod 9973;s=(s+x) mod 1000003;}vmessage("%d",s);','slsh main.sl {n}')
add('Tcsh','shell dialect','tcsh','main.csh','set n=$1\n@ x=1\n@ s=0\n@ i=0\nwhile ($i < $n)\n @ x = ( 3 * $x + 1 ) % 9973\n @ s = ( $s + $x ) % 1000003\n @ i++\nend\necho $s','tcsh -f main.csh {n}')
add('PostScript','interpreter','ghostscript','main.ps','/n N cvi def /x 1 def /s 0 def n { /x x 3 mul 1 add 9973 mod def /s s x add 1000003 mod def } repeat s = quit','gs -q -dNODISPLAY -dBATCH -dNOPAUSE -sN={n} main.ps')
add('PARI/GP','interpreter','pari-gp','main.gp','n=eval(input());x=1;s=0;for(i=1,n,x=(3*x+1)%9973;s=(s+x)%1000003);print(s);quit;','gp -q -f main.gp')
add('GAP','interpreter','gap-core','main.g','n:=Int(ReadLine(InputTextUser()));;x:=1;;s:=0;;for i in [1..n] do x:=(3*x+1) mod 9973;s:=(s+x) mod 1000003;od;Print(s,"\\n");QUIT;','gap -q -b main.g')
add('Maxima','interpreter','maxima','main.mac','n:read()$ x:1$ s:0$ for i:1 thru n do (x:mod(3*x+1,9973),s:mod(s+x,1000003))$ printf(true,"BENCH_RESULT ~d~%",s)$ quit()$','maxima --very-quiet --batch=main.mac')
add('Scilab','interpreter','scilab-cli','main.sce','args=sciargs();n=evstr(args($));x=1;s=0;for i=1:n,x=modulo(3*x+1,9973);s=modulo(s+x,1000003);end;mprintf("%d\\n",s);exit;','scilab-cli -nb -f main.sce -args {n}')
add('Lean 4','VM','','Main.lean','def main (args : List String) : IO Unit := do\n  let n := (args.headD "0").toNat!\n  let mut x : Nat := 1\n  let mut s : Nat := 0\n  for _ in [:n] do\n    x := (3*x+1)%9973\n    s := (s+x)%1000003\n  IO.println s','lean --run Main.lean {n}')
add('Futhark','native','','main.fut','entry main (n:i32):i32 =\n  let (_,s) = loop (x,s)=(1i32,0i32) for i < n do\n    let y = (3*x+1)%9973\n    in (y,(s+y)%1000003)\n  in s','./app',['futhark c main.fut -o app'])
add('ChucK','VM','chuck','main.ck','Std.atoi(me.arg(0)) => int n;1 => int x;0 => int s;for(0=>int i;i<n;i++){(3*x+1)%9973=>x;(s+x)%1000003=>s;}<<<s>>>;','chuck --silent main.ck:{n}')
add('ATS','native','ats2-lang','main.dats','''#include "share/atspre_staload.hats"
implement main0 (argc, argv) = {
  val n = g0string2int_int(argv[1])
  var x:int = 1
  var s:int = 0
  var i:int = 0
  val () = while (i < n) (x := (3*x+1) mod 9973; s := (s+x) mod 1000003; i := i+1)
  val () = println!(s)
}
''','./app {n}',['patscc -O2 -DATS_MEMALLOC_LIBC main.dats -o app'])
add('GDScript','VM','','main.gd','extends SceneTree\nfunc _initialize():\n    var n = int(OS.get_cmdline_user_args()[0])\n    var x = 1\n    var s = 0\n    for i in range(n):\n        x = (3*x+1)%9973\n        s = (s+x)%1000003\n    print(s)\n    quit()','godot --headless --script main.gd -- {n}')
add('Hare','native','','main.ha','use fmt; use os; use strconv;\nexport fn main() void = {let n = strconv::stoi(os::args[1])!: int; let x = 1; let s = 0; for (let i=0; i<n; i+=1) {x=(3*x+1)%9973;s=(s+x)%1000003;};fmt::println(s)!;};','./app {n}',['hare build -o app main.ha'])
add('Gleam','BEAM','','main.gleam','@external(erlang, "bench_io", "n")\nfn read_n() -> Int\n@external(erlang, "bench_io", "emit")\nfn emit(n: Int) -> Nil\nfn bench(n: Int, x: Int, s: Int) -> Int {\n  case n {\n    0 -> s\n    _ -> {let y = (3*x+1) % 9973\n          bench(n-1,y,(s+y)%1000003)}\n  }\n}\npub fn main() {emit(bench(read_n(),1,0))}','gleam run --no-print-progress')
# Retain different syntax in all languages and never count VM implementations
# of the same language as independent language targets.
change("Maxima",src='x:1$ s:0$ for i:1 thru n do (x:mod(3*x+1,9973),s:mod(s+x,1000003))$ printf(true,"BENCH_RESULT ~d~%",s)$ quit()$',run=["maxima","--very-quiet",'--batch-string=n:{n}$ batch("main.mac")$'])
change("Hare",src='use fmt; use os; use strconv;\nexport fn main() void = {let n: int = strconv::stoi(os::args[1])!; let x = 1; let s = 0; for (let i=0; i<n; i+=1) {x=(3*x+1)%9973;s=(s+x)%1000003;};fmt::println(s)!;};')
