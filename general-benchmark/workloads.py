"""Insert identical checksum workloads in the 32 previously validated RAM programs.
Each phase prints an answer then waits for a new line; collection remains last.
"""
def enhance(name,src):
    def insert(anchor,block):
        assert src.count(anchor)==1,(name,anchor)
        return src.replace(anchor,anchor+block,1)
    if name=="Lumino":
        src=src.replace('lumlan.cprint("READY\\n")', '''lumlan.defin("step",(x:(int),i:(int)),return:(int)):{return (x*17+i)%1000003}
lumlan.cprint("READY\\n")''')
        return insert("lumlan.cscan(n)",r'''
var gate:(int)=0
var x:(int)=1
for(i:(int)=0,i<n,i++):{x=(x*17+i)%1000003}
lumlan.cprint("INT ",x,"\n")
lumlan.cscan(gate)
var f:(float)=0.5
for(i:(int)=0,i<n,i++):{f=f*0.99999+(i%97)*0.00001}
lumlan.cprint("FLOAT ",f,"\n")
lumlan.cscan(gate)
x=1
for(i:(int)=0,i<n,i++):{x=function("step",(x,i))}
lumlan.cprint("CALL ",x,"\n")
lumlan.cscan(gate)
var sl:(int)=0
for(i:(int)=0,i<n,i++):{var st:(string)="lumino\\f{i%1000}" sl+=st.len()}
lumlan.cprint("STRING ",sl,"\n")
lumlan.cscan(gate)
'''.replace('\\\\f','\\f'))
    if name=="C":
        src=src.replace("int x;scanf", "int final_gate;scanf").replace("\"%d\",&x);printf", "\"%d\",&final_gate);printf").replace("int main()", "static int64_t step(int64_t x,int i){return (x*17+i)%1000003;}\nint main()")
        return insert('scanf("%d",&n);',r'''
int gate;int64_t x=1;for(int i=0;i<n;i++)x=(x*17+i)%1000003;
printf("INT %lld\n",(long long)x);fflush(stdout);scanf("%d",&gate);
double f=.5;for(int i=0;i<n;i++)f=f*0.99999+(i%97)*0.00001;
printf("FLOAT %.12f\n",f);fflush(stdout);scanf("%d",&gate);
x=1;for(int i=0;i<n;i++)x=step(x,i);
printf("CALL %lld\n",(long long)x);fflush(stdout);scanf("%d",&gate);
int64_t sl=0;char buf[64];for(int i=0;i<n;i++)sl+=snprintf(buf,sizeof buf,"lumino%d",i%1000);
printf("STRING %lld\n",(long long)sl);fflush(stdout);scanf("%d",&gate);
''')
    if name=="C++":
        src=src.replace('#include <vector>','#include <vector>\n#include <string>\n#include <iomanip>\nlong long step(long long x,int i){return (x*17+i)%1000003;}')
        return insert('std::cin>>n;', '''
int gate;long long x=1;for(int i=0;i<n;i++)x=(x*17+i)%1000003;std::cout<<"INT "<<x<<std::endl;std::cin>>gate;
double f=.5;for(int i=0;i<n;i++)f=f*0.99999+(i%97)*0.00001;std::cout<<"FLOAT "<<std::setprecision(14)<<f<<std::endl;std::cin>>gate;
x=1;for(int i=0;i<n;i++)x=step(x,i);std::cout<<"CALL "<<x<<std::endl;std::cin>>gate;
long long sl=0;for(int i=0;i<n;i++)sl+=("lumino"+std::to_string(i%1000)).size();std::cout<<"STRING "<<sl<<std::endl;std::cin>>gate;
''')
    if name=="Rust":
        src=src.replace('fn main()', 'fn step(x:i64,i:usize)->i64{(x*17+i as i64)%1000003}\nfn main()')
        return insert('let n=read();', '''
let mut x:i64=1;for i in 0..n{x=(x*17+i as i64)%1000003;}println!("INT {}",x);io::stdout().flush().unwrap();read();
let mut f:f64=0.5;for i in 0..n{f=f*0.99999+(i%97) as f64*0.00001;}println!("FLOAT {:.12}",f);io::stdout().flush().unwrap();read();
x=1;for i in 0..n{x=step(x,i);}println!("CALL {}",x);io::stdout().flush().unwrap();read();
let mut sl=0;for i in 0..n{sl+=format!("lumino{}",i%1000).len();}println!("STRING {}",sl);io::stdout().flush().unwrap();read();
''')
    if name=="Go":
        src=src.replace('import "fmt"','import ("fmt";"strconv")\nfunc step(x int64,i int)int64{return (x*17+int64(i))%1000003}')
        return insert('fmt.Scan(&n);', '''
var gate int;var x int64=1;for i:=0;i<n;i++{x=(x*17+int64(i))%1000003};fmt.Println("INT",x);fmt.Scan(&gate);
f:=0.5;for i:=0;i<n;i++{f=f*.99999+float64(i%97)*.00001};fmt.Println("FLOAT",f);fmt.Scan(&gate);
x=1;for i:=0;i<n;i++{x=step(x,i)};fmt.Println("CALL",x);fmt.Scan(&gate);
sl:=0;for i:=0;i<n;i++{sl+=len("lumino"+strconv.Itoa(i%1000))};fmt.Println("STRING",sl);fmt.Scan(&gate);
''')
    if name=="Java":
        src=src.replace("public class Main{","public class Main{static long step(long x,int i){return (x*17+i)%1000003;}")
        return insert('int n=Integer.parseInt(r.readLine());','''
long x=1;for(int i=0;i<n;i++)x=(x*17+i)%1000003;System.out.println("INT "+x);r.readLine();
double f=.5;for(int i=0;i<n;i++)f=f*0.99999+(i%97)*0.00001;System.out.println("FLOAT "+f);r.readLine();
x=1;for(int i=0;i<n;i++)x=step(x,i);System.out.println("CALL "+x);r.readLine();
long sl=0;for(int i=0;i<n;i++)sl+=("lumino"+(i%1000)).length();System.out.println("STRING "+sl);r.readLine();
''')
    if name=="Kotlin":
        src='fun step(x:Long,i:Int):Long=(x*17+i)%1000003\n'+src
        return insert('val n=readLine()!!.toInt();','''
var x=1L;for(i in 0 until n){x=(x*17+i)%1000003};println("INT $x");readLine();
var f=0.5;for(i in 0 until n){f=f*0.99999+(i%97)*0.00001};println("FLOAT $f");readLine();
x=1L;for(i in 0 until n){x=step(x,i)};println("CALL $x");readLine();
var sl=0L;for(i in 0 until n){sl+=("lumino"+(i%1000)).length};println("STRING $sl");readLine();
''')
    if name=="C#":
        return insert('int n=int.Parse(Console.ReadLine()!);','''
static long Step(long x,int i)=>(x*17+i)%1000003;
long q=1;for(int i=0;i<n;i++)q=(q*17+i)%1000003;Console.WriteLine("INT "+q);Console.ReadLine();
double f=.5;for(int i=0;i<n;i++)f=f*0.99999+(i%97)*0.00001;Console.WriteLine("FLOAT "+f.ToString(System.Globalization.CultureInfo.InvariantCulture));Console.ReadLine();
q=1;for(int i=0;i<n;i++)q=Step(q,i);Console.WriteLine("CALL "+q);Console.ReadLine();
long sl=0;for(int i=0;i<n;i++)sl+=("lumino"+(i%1000)).Length;Console.WriteLine("STRING "+sl);Console.ReadLine();
''')
    if name=="F#":
        return insert('let n = int (Console.ReadLine())','''
let step (x:int64) (i:int) = (x*17L+int64 i)%1000003L
let mutable x=1L
for i in 0..n-1 do x <- (x*17L+int64 i)%1000003L
printfn "INT %d" x
Console.ReadLine() |> ignore
let mutable f=0.5
for i in 0..n-1 do f <- f*0.99999+float(i%97)*0.00001
printfn "FLOAT %.12f" f
Console.ReadLine() |> ignore
x <- 1L
for i in 0..n-1 do x <- step x i
printfn "CALL %d" x
Console.ReadLine() |> ignore
let mutable sl=0
for i in 0..n-1 do sl <- sl+("lumino"+string(i%1000)).Length
printfn "STRING %d" sl
Console.ReadLine() |> ignore
''')
    if name=="Swift":
        src=src.replace('import Glibc','import Glibc\nfunc step(_ x:Int64,_ i:Int)->Int64{(x*17+Int64(i))%1000003}')
        return insert('let n=Int(readLine()!)!',r'''
var x:Int64=1
for i in 0..<n{x=(x*17+Int64(i))%1000003}
print("INT \(x)");fflush(stdout);_=readLine()
var f=0.5
for i in 0..<n{f=f*0.99999+Double(i%97)*0.00001}
print("FLOAT \(f)");fflush(stdout);_=readLine()
x=1
for i in 0..<n{x=step(x,i)}
print("CALL \(x)");fflush(stdout);_=readLine()
var sl=0
for i in 0..<n{sl+=("lumino"+String(i%1000)).utf8.count}
print("STRING \(sl)");fflush(stdout);_=readLine()
''')
    if name=="Fortran":
        src=src.replace('integer(int64) :: s','integer(int64) :: s,x,sl\nreal(8) :: f\ncharacter(32) :: buf')
        src=src.replace('end program','contains\nfunction step(x,i) result(y)\ninteger(int64), intent(in)::x\ninteger,intent(in)::i\ninteger(int64)::y\ny=mod(x*17+i,1000003_int64)\nend function\nend program')
        return insert('read(*,*) n','''
x=1
do i=0,n-1
 x=mod(x*17+i,1000003_int64)
end do
print '(A,I0)','INT ',x
flush(output_unit)
read(*,*) z
f=0.5d0
do i=0,n-1
 f=f*0.99999d0+mod(i,97)*0.00001d0
end do
print '(A,F20.12)','FLOAT ',f
flush(output_unit)
read(*,*) z
x=1
do i=0,n-1
 x=step(x,i)
end do
print '(A,I0)','CALL ',x
flush(output_unit)
read(*,*) z
sl=0
do i=0,n-1
 write(buf,'(A,I0)') 'lumino',mod(i,1000)
 sl=sl+len_trim(buf)
end do
print '(A,I0)','STRING ',sl
flush(output_unit)
read(*,*) z
''')
    if name=="Ada":
        src=src.replace('with Ada.Text_IO; use Ada.Text_IO;','with Ada.Text_IO; use Ada.Text_IO;\nwith Ada.Strings.Fixed; use Ada.Strings.Fixed;\nwith Ada.Strings; use Ada.Strings;')
        src=src.replace('A : Ptr; S : Long_Long_Integer := 0;', '''A : Ptr; S : Long_Long_Integer := 0;
X, SL : Long_Long_Integer := 0;
F : Long_Float := 0.5;
function Step(X:Long_Long_Integer;I:Integer) return Long_Long_Integer is
begin return (X*17+Long_Long_Integer(I)) mod 1000003; end Step;
procedure Gate is Z:constant String:=Get_Line; begin null; end Gate;
''')
        return insert("N := Integer'Value(Get_Line);",'''
X:=1;
for I in 0..N-1 loop X:=(X*17+Long_Long_Integer(I)) mod 1000003;end loop;
Put("INT ");IO.Put(X,Width=>0);New_Line;Flush;Gate;
for I in 0..N-1 loop F:=F*0.99999+Long_Float(I mod 97)*0.00001;end loop;
Put_Line("FLOAT "&Long_Float'Image(F));Flush;Gate;
X:=1;
for I in 0..N-1 loop X:=Step(X,I);end loop;
Put("CALL ");IO.Put(X,Width=>0);New_Line;Flush;Gate;
for I in 0..N-1 loop SL:=SL+6+Long_Long_Integer(Trim(Integer'Image(I mod 1000),Both)'Length);end loop;
Put("STRING ");IO.Put(SL,Width=>0);New_Line;Flush;Gate;
''')
    if name=="Pascal":
        src=src.replace('s:Int64;','s,x,sl:Int64; f:double; buf:string;\nfunction step(x:Int64;i:longint):Int64; begin step:=(x*17+i) mod 1000003; end;')
        return insert('readln(n);','''
x:=1;for i:=0 to n-1 do x:=(x*17+i) mod 1000003;writeln('INT ',x);flush(output);readln(z);
f:=0.5;for i:=0 to n-1 do f:=f*0.99999+(i mod 97)*0.00001;writeln('FLOAT ',f:0:12);flush(output);readln(z);
x:=1;for i:=0 to n-1 do x:=step(x,i);writeln('CALL ',x);flush(output);readln(z);
sl:=0;for i:=0 to n-1 do begin str(i mod 1000,buf);sl:=sl+length('lumino'+buf);end;writeln('STRING ',sl);flush(output);readln(z);
''')
    if name=="Nim":
        return insert('let n=parseInt(readLine(stdin))','''
proc step(x:int64,i:int):int64 = (x*17+int64(i)) mod 1000003
var x:int64=1
for i in 0..<n: x=(x*17+int64(i)) mod 1000003
echo "INT ",x
flushFile(stdout)
discard readLine(stdin)
var f=0.5
for i in 0..<n: f=f*0.99999+float(i mod 97)*0.00001
echo "FLOAT ",f
flushFile(stdout)
discard readLine(stdin)
x=1
for i in 0..<n: x=step(x,i)
echo "CALL ",x
flushFile(stdout)
discard readLine(stdin)
var sl=0
for i in 0..<n: sl+=("lumino" & $(i mod 1000)).len
echo "STRING ",sl
flushFile(stdout)
discard readLine(stdin)
''')
    if name=="OCaml":
        return insert('let n = int_of_string (read_line ()) in',r'''
  let step x i = (x*17+i) mod 1000003 in
  let x=ref 1 in
  for i=0 to n-1 do x:=(!x*17+i) mod 1000003 done;
  Printf.printf "INT %d\n%!" !x; ignore(read_line());
  let f=ref 0.5 in
  for i=0 to n-1 do f:= !f *. 0.99999 +. float_of_int(i mod 97) *. 0.00001 done;
  Printf.printf "FLOAT %.12f\n%!" !f; ignore(read_line());
  x:=1;for i=0 to n-1 do x:=step !x i done;
  Printf.printf "CALL %d\n%!" !x;ignore(read_line());
  let sl=ref 0 in
  for i=0 to n-1 do sl:= !sl+String.length("lumino"^string_of_int(i mod 1000)) done;
  Printf.printf "STRING %d\n%!" !sl;ignore(read_line());
''')
    if name=="Haskell":
        return insert('  n <- readLn :: IO Int','''
  let step x i = (x*17+i) `mod` 1000003 :: Int
  let x = foldl' (\\v i -> (v*17+i) `mod` 1000003) (1::Int) [0..n-1]
  putStrLn ("INT " ++ show x)
  _ <- getLine
  let f = foldl' (\\v i -> v*0.99999+fromIntegral(i `mod` 97)*0.00001) (0.5::Double) [0..n-1]
  putStrLn ("FLOAT " ++ show f)
  _ <- getLine
  let q = foldl' step 1 [0..n-1]
  putStrLn ("CALL " ++ show q)
  _ <- getLine
  let sl = foldl' (\\v i -> v + length("lumino"++show(i `mod` 1000))) 0 [0..n-1]
  putStrLn ("STRING " ++ show sl)
  _ <- getLine
''')
    if name=="Python":
        return insert('n=int(input())','''
def step(x,i):return (x*17+i)%1000003
x=1
for i in range(n):x=(x*17+i)%1000003
print("INT",x,flush=True);input()
f=0.5
for i in range(n):f=f*0.99999+(i%97)*0.00001
print("FLOAT",f,flush=True);input()
x=1
for i in range(n):x=step(x,i)
print("CALL",x,flush=True);input()
sl=0
for i in range(n):sl+=len("lumino"+str(i%1000))
print("STRING",sl,flush=True);input()
''')
    if name=="Ruby":
        return insert('n=gets.to_i','''
def step(x,i);(x*17+i)%1000003;end
x=1;n.times{|i|x=(x*17+i)%1000003};puts "INT #{x}";gets
f=0.5;n.times{|i|f=f*0.99999+(i%97)*0.00001};puts "FLOAT #{f}";gets
x=1;n.times{|i|x=step(x,i)};puts "CALL #{x}";gets
sl=0;n.times{|i|sl+=("lumino"+(i%1000).to_s).length};puts "STRING #{sl}";gets
''')
    if name=="Perl":
        return insert('chomp $n;',r'''
sub step{my($x,$i)=@_;return ($x*17+$i)%1000003;}
my $x=1;for(my $i=0;$i<$n;$i++){$x=($x*17+$i)%1000003;}print "INT $x\n";<STDIN>;
my $f=0.5;for(my $i=0;$i<$n;$i++){$f=$f*0.99999+($i%97)*0.00001;}print "FLOAT $f\n";<STDIN>;
$x=1;for(my $i=0;$i<$n;$i++){$x=step($x,$i);}print "CALL $x\n";<STDIN>;
my $sl=0;for(my $i=0;$i<$n;$i++){$sl+=length("lumino".($i%1000));}print "STRING $sl\n";<STDIN>;
''')
    if name=="PHP":
        return insert('$n=(int)trim(fgets(STDIN));',r'''
function step($x,$i){return ($x*17+$i)%1000003;}
$x=1;for($i=0;$i<$n;$i++){$x=($x*17+$i)%1000003;}echo "INT $x\n";flush();fgets(STDIN);
$f=0.5;for($i=0;$i<$n;$i++){$f=$f*0.99999+($i%97)*0.00001;}echo "FLOAT $f\n";flush();fgets(STDIN);
$x=1;for($i=0;$i<$n;$i++){$x=step($x,$i);}echo "CALL $x\n";flush();fgets(STDIN);
$sl=0;for($i=0;$i<$n;$i++){$sl+=strlen("lumino".($i%1000));}echo "STRING $sl\n";flush();fgets(STDIN);
''')
    if name=="Lua":
        return insert('local n=tonumber(io.read())','''
local function step(x,i)return (x*17+i)%1000003 end
local x=1;for i=0,n-1 do x=(x*17+i)%1000003 end;print("INT "..x);io.flush();io.read()
local f=0.5;for i=0,n-1 do f=f*0.99999+(i%97)*0.00001 end;print("FLOAT "..f);io.flush();io.read()
x=1;for i=0,n-1 do x=step(x,i) end;print("CALL "..x);io.flush();io.read()
local sl=0;for i=0,n-1 do sl=sl+#("lumino"..(i%1000)) end;print("STRING "..sl);io.flush();io.read()
''')
    if name=="JavaScript":
        return insert('const n=read();','''
function step(x,i){return (x*17+i)%1000003}
let x=1;for(let i=0;i<n;i++)x=(x*17+i)%1000003;console.log("INT",x);read();
let f=0.5;for(let i=0;i<n;i++)f=f*0.99999+(i%97)*0.00001;console.log("FLOAT",f);read();
x=1;for(let i=0;i<n;i++)x=step(x,i);console.log("CALL",x);read();
let sl=0;for(let i=0;i<n;i++)sl+=("lumino"+(i%1000)).length;console.log("STRING",sl);read();
''')
    if name=="Tcl":
        return insert('gets stdin n','''
proc step {x i} {expr {($x*17+$i)%1000003}}
set x 1;for {set i 0} {$i<$n} {incr i} {set x [expr {($x*17+$i)%1000003}]};puts "INT $x";flush stdout;gets stdin gate
set f 0.5;for {set i 0} {$i<$n} {incr i} {set f [expr {$f*0.99999+($i%97)*0.00001}]};puts "FLOAT $f";flush stdout;gets stdin gate
set x 1;for {set i 0} {$i<$n} {incr i} {set x [step $x $i]};puts "CALL $x";flush stdout;gets stdin gate
set sl 0;for {set i 0} {$i<$n} {incr i} {incr sl [string length "lumino[expr {$i%1000}]"]};puts "STRING $sl";flush stdout;gets stdin gate
''')
    if name=="Bash":
        # Bash has no native float arithmetic. Mark it unsupported, do not invoke external calculators.
        return insert('read -r n','''
step(){ x=$(( (x*17+$1)%1000003 )); }
x=1;for ((i=0;i<n;i++)); do x=$(( (x*17+i)%1000003 )); done;echo "INT $x";read -r gate
echo "FLOAT UNSUPPORTED";read -r gate
x=1;for ((i=0;i<n;i++)); do step "$i"; done;echo "CALL $x";read -r gate
sl=0;for ((i=0;i<n;i++)); do st="lumino$((i%1000))";((sl+=${#st}));done;echo "STRING $sl";read -r gate
''')
    if name=="AWK":
        src='function step(x,i){return (x*17+i)%1000003}\n'+src
        return insert('getline n;',r'''
 x=1;for(i=0;i<n;i++)x=(x*17+i)%1000003;printf "INT %.0f\n",x;fflush();getline gate;
 f=0.5;for(i=0;i<n;i++)f=f*0.99999+(i%97)*0.00001;printf "FLOAT %.12f\n",f;fflush();getline gate;
 x=1;for(i=0;i<n;i++)x=step(x,i);printf "CALL %.0f\n",x;fflush();getline gate;
 sl=0;for(i=0;i<n;i++)sl+=length("lumino" (i%1000));printf "STRING %.0f\n",sl;fflush();getline gate;
''')
    if name=="R":
        return insert('n <- as.integer(readLines(con,n=1))',r'''
step <- function(x,i) (x*17+i)%%1000003
x <- 1;for(i in 0:(n-1))x <- (x*17+i)%%1000003
cat(sprintf("INT %.0f\n",x));flush(stdout());invisible(readLines(con,n=1))
f <- 0.5;for(i in 0:(n-1))f <- f*0.99999+(i%%97)*0.00001
cat(sprintf("FLOAT %.12f\n",f));flush(stdout());invisible(readLines(con,n=1))
x <- 1;for(i in 0:(n-1))x <- step(x,i)
cat(sprintf("CALL %.0f\n",x));flush(stdout());invisible(readLines(con,n=1))
sl <- 0;for(i in 0:(n-1))sl <- sl+nchar(paste0("lumino",i%%1000))
cat(sprintf("STRING %.0f\n",sl));flush(stdout());invisible(readLines(con,n=1))
''')
    if name=="Scheme (Guile)":
        return insert('(define n (read))','''
(define (step x i) (modulo (+ (* x 17) i) 1000003))
(define (emit key x) (display key)(display " ")(display x)(newline)(force-output)(read))
(define x 1)
(do ((i 0 (+ i 1))) ((= i n)) (set! x (modulo (+ (* x 17) i) 1000003)))
(emit "INT" x)
(define f 0.5)
(do ((i 0 (+ i 1))) ((= i n)) (set! f (+ (* f 0.99999) (* (modulo i 97) 0.00001))))
(emit "FLOAT" f)
(set! x 1)
(do ((i 0 (+ i 1))) ((= i n)) (set! x (step x i)))
(emit "CALL" x)
(define sl 0)
(do ((i 0 (+ i 1))) ((= i n)) (set! sl (+ sl (string-length (string-append "lumino" (number->string (modulo i 1000)))))))
(emit "STRING" sl)
''')
    if name=="Racket":
        return insert('(define n (string->number (read-line)))','''
(define (step x i) (modulo (+ (* x 17) i) 1000003))
(define (emit key x) (printf "~a ~a~n" key x)(flush-output)(void (read-line)))
(emit "INT" (for/fold ([x 1]) ([i (in-range n)]) (modulo (+ (* x 17) i) 1000003)))
(emit "FLOAT" (for/fold ([f 0.5]) ([i (in-range n)]) (+ (* f 0.99999) (* (modulo i 97) 0.00001))))
(emit "CALL" (for/fold ([x 1]) ([i (in-range n)]) (step x i)))
(emit "STRING" (for/sum ([i (in-range n)]) (string-length (string-append "lumino" (number->string (modulo i 1000))))))
''')
    if name=="Erlang":
        src=src.replace('run() ->','''step(X,I)->(X*17+I) rem 1000003.
intloop(N,N,X)->X;intloop(I,N,X)->intloop(I+1,N,(X*17+I) rem 1000003).
floatloop(N,N,X)->X;floatloop(I,N,X)->floatloop(I+1,N,X*0.99999+(I rem 97)*0.00001).
callloop(N,N,X)->X;callloop(I,N,X)->callloop(I+1,N,step(X,I)).
strloop(N,N,X)->X;strloop(I,N,X)->strloop(I+1,N,X+length("lumino"++integer_to_list(I rem 1000))).
run() ->''')
        return insert('N=list_to_integer(string:trim(io:get_line(""))),','''
 io:format("INT ~B~n",[intloop(0,N,1)]),io:get_line(""),
 io:format("FLOAT ~.12f~n",[floatloop(0,N,0.5)]),io:get_line(""),
 io:format("CALL ~B~n",[callloop(0,N,1)]),io:get_line(""),
 io:format("STRING ~B~n",[strloop(0,N,0)]),io:get_line(""),
''')
    if name=="Elixir":
        src='defmodule Steps do\n def step(x,i), do: rem(x*17+i,1000003)\nend\n'+src
        return insert('n=IO.gets("") |> String.trim() |> String.to_integer()','''
IO.puts("INT #{Enum.reduce(0..(n-1),1,fn i,x -> rem(x*17+i,1000003) end)}");IO.gets("")
IO.puts("FLOAT #{Enum.reduce(0..(n-1),0.5,fn i,f -> f*0.99999+rem(i,97)*0.00001 end)}");IO.gets("")
IO.puts("CALL #{Enum.reduce(0..(n-1),1,fn i,x -> Steps.step(x,i) end)}");IO.gets("")
IO.puts("STRING #{Enum.reduce(0..(n-1),0,fn i,s -> s+byte_size("lumino"<>Integer.to_string(rem(i,1000))) end)}");IO.gets("")
''')
    if name=="D":
        src=src.replace('void main()', 'long step(long x,int i){return (x*17+i)%1000003;}\nvoid main()')
        return insert('auto n=readln().strip.to!int;','''
long x=1;foreach(i;0..n)x=(x*17+i)%1000003;writeln("INT ",x);stdout.flush();readln();
double f=0.5;foreach(i;0..n)f=f*0.99999+(i%97)*0.00001;writefln("FLOAT %.12f",f);stdout.flush();readln();
x=1;foreach(i;0..n)x=step(x,i);writeln("CALL ",x);stdout.flush();readln();
long sl=0;foreach(i;0..n)sl+=("lumino"~to!string(i%1000)).length;writeln("STRING ",sl);stdout.flush();readln();
''')
    if name=="PowerShell":
        return insert('$n=[int][Console]::ReadLine()','''
function Step([long]$x,[int]$i){return ($x*17+$i)%1000003}
[long]$x=1;for($i=0;$i -lt $n;$i++){$x=($x*17+$i)%1000003};[Console]::WriteLine("INT $x");[void][Console]::ReadLine()
[double]$f=0.5;for($i=0;$i -lt $n;$i++){$f=$f*0.99999+($i%97)*0.00001};[Console]::WriteLine("FLOAT "+$f.ToString("R",[cultureinfo]::InvariantCulture));[void][Console]::ReadLine()
$x=1;for($i=0;$i -lt $n;$i++){$x=Step $x $i};[Console]::WriteLine("CALL $x");[void][Console]::ReadLine()
[long]$sl=0;for($i=0;$i -lt $n;$i++){$sl+=("lumino"+($i%1000)).Length};[Console]::WriteLine("STRING $sl");[void][Console]::ReadLine()
''')
    raise ValueError(name)
