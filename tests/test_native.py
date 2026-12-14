"""Black-box tests for the standalone C++ implementation (no Python runtime dependency)."""
import os
import subprocess
import tempfile
import unittest
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
BIN = Path(os.environ.get('LUMINO_NATIVE', ROOT / ('dist/lumino.exe' if os.name == 'nt' else 'lumino-linux'))).resolve()
class NativeTests(unittest.TestCase):
    def cli(self, *args, stdin=None):
        return subprocess.run([str(BIN), *map(str,args)], cwd=ROOT, input=stdin, text=True, capture_output=True, timeout=15)
    def code(self, code, ok=True, msg=None, check=False):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/'source with spaces.lmno';p.write_text(code, encoding='utf-8')
            r=self.cli(*(['check',p] if check else [p]))
        if ok: self.assertEqual(r.returncode,0,r.stderr)
        else: self.assertNotEqual(r.returncode,0,r.stdout)
        if msg:self.assertIn(msg,r.stderr)
        return r
    def test_examples(self):
        for name in ('test','modules','interpolation','advanced','classes','custom_module'):
            with self.subTest(name=name):
                r=self.cli(ROOT/'examples'/f'{name}.lmno');self.assertEqual(r.returncode,0,r.stderr)
    def test_guess_check(self): self.assertEqual(self.cli('check','examples/guess.lmno').returncode,0)
    def test_const(self):
        for st in ('x=2','x++','x+=2','x.del()'): self.code('var x:(const int)=1\n'+st,False,'constant')
    def test_const_requires_value(self):self.code('var x:(const int)',False,'initialization')
    def test_modifiers(self):self.code('var x:(global tmp int)=1',False,'modifiers')
    def test_tmp(self):self.code('if (TRUE):{var x(tmp int)=1} x=2',False,'undefined')
    def test_tmp_closure(self):self.code('addm //lumlan// lumlan.init() lumlan.defin("f",(),any):{var x:(tmp int)=4 return lambda():x} var fn:(any)=function("f",()) fn()',False,'undefined')
    def test_bigint(self):self.code('var x:(int)=2**20000 var y:(int)=-x var z=x*x var n:(int)=18446744073709551616 n++ assert(z==2**40000 AND y==-(2**20000) AND n==2**64+1)')
    def test_no_long(self):self.code('var x:(long)=1',False,'unknown type',True)
    def test_inference(self):self.code('var x=2 x="no"',False,'expected int')
    def test_byte_char(self):
        for st in ('var x:(byte)=256','var x:(byte)=-1','var x:(char)="ab"'):self.code(st,False)
        self.code('var x:(char)="é"')
    def test_removed_syntax(self):
        for st in ('var x:(list)=[]','var x=8//2','var x=1&2','var x=1|2','var x=~1','var x=1<<2','var x=1>>2','var x=(TRUE ? 1 : 2)','range(3)','repeat (3):{pass}','do:{pass} while (FALSE)','while (TRUE):{break}','while (TRUE):{continue}','break:<"foo">','from <"f"> return 1','lumlan.defin(name:(string)="f",(),return:(void)):{pass}'):
            with self.subTest(st=st):self.code(st,False,check=True)
    def test_operators(self):self.code('assert(7/%3==2 AND -7/%3==-3 AND -7%3==2 AND (5 BAND 3)==1 AND (5 BOR 3)==7 AND (5 XOR 3)==6 AND BNOT 5==-6 AND (3 LSHIFT 4)==48 AND (48 RSHIFT 4)==3 AND (1 BOR 2 BAND 4)==1)')
    def test_targeted_loops(self):self.code('var n=0 for (i:(int)=0,i<3,i++):{while (TRUE):{n++ continue:<"for">} n+=100} var m=0 while (TRUE):{for (i:(int)=0,i<3,i++):{m++ break:<"while">}} var k=0 for (i:(int) in [1,2,3]):{k++ break:<"for">} assert(n==3 AND m==1 AND k==1)')
    def test_returns(self):self.code('addm //lumlan// lumlan.init() lumlan.defin(name:(string)="add",(a:(int),b:(int)),return:(int)):{return a+b} var result:(int)=function("add",(2,3)) assert(result==5) lumlan.defin(name:(string)="f",(),return:(VOID)):{return} lumlan.defin(name:(string)="g",(),return):{return} function("f",()) function("g",())')
    def test_direct_call_rejected(self):self.code('addm //lumlan// lumlan.init() lumlan.defin("f",(),VOID):{return} f()',False,'call named functions')
    def test_function_loop_boundary(self):self.code('addm //lumlan// lumlan.init() lumlan.defin("f",(),VOID):{break:<"while">} while (TRUE):{function("f",())}',False,'not inside this function')
    def test_global(self):self.code('addm //lumlan// lumlan.init() lumlan.defin("f",(),VOID):{var x:(global const int)=3} function("f",()) assert(x==3)')
    def test_module_alias(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d);(p/'custom.lmno').write_text('var x:(int)=1');(p/'main.lmno').write_text('addm //custom// as //a// addm //custom// as //b// a.init() assert(from #b# use {x}==1)');r=self.cli(p/'main.lmno');self.assertEqual(r.returncode,0,r.stderr)
    def test_circular(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d);(p/'a.lmno').write_text('addm //b// b.init()');(p/'b.lmno').write_text('addm //a// a.init()');(p/'main.lmno').write_text('addm //a// a.init()');r=self.cli(p/'main.lmno');self.assertNotEqual(r.returncode,0);self.assertIn('circular',r.stderr)
    def test_repl(self):
        r=self.cli(stdin='var x:(const int)=5\nx*2\nx=4\nx\nexit()\n');self.assertEqual(r.returncode,0,r.stderr);self.assertIn('10',r.stdout);self.assertIn('constant',r.stderr);self.assertIn('>>> 5',r.stdout)
    def test_exit(self):self.assertEqual(self.code('exit(7)',False).returncode,7)
    def test_new(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/'new project';self.assertEqual(self.cli('new',p).returncode,0);self.assertEqual(self.cli(p/'main.lmno').stdout,'Hello World!\n');self.assertNotEqual(self.cli('new',p).returncode,0)
    def test_docs(self):self.assertEqual(self.cli('docs').returncode,0)
    def test_interpolation(self):self.code(r'var x=2 var msg="\f{x*2}" var literal="\\f{x}" assert(msg=="4" AND literal=="\\f{x}")')
    def test_enum(self):self.code('enum State:{ON,OFF} assert(State.OFF.index==1)')
    def test_assert(self):self.code('assert(FALSE,"bad")',False,'bad')
    def test_set_dict(self):self.code('assert(set([1,2])==set([2,1])) assert((set([1,2]) BAND set([2,3]))==set([2])) assert({"a":1}=={"a":1})')
    def test_tuples(self):
        self.code('var a:(tuple)=() var b:(tuple)=(2,) var c:(tuple)=(2,3) assert(a.len()==0 AND b.len()==1 AND c[1]==3) addm //lumlan// lumlan.init() lumlan.defin("one",(x:(int)),int):{return x*x} assert(function("one",(2,))==4)')
    def test_tuple_rejection(self):
        for source in ('function("f",[])','lumlan.defin("f",[],VOID):{pass}'):
            self.code(source,False,check=True)
        self.code('addm //lumlan// lumlan.init() lumlan.defin("f",(x:(int)),int):{return x} function("f",(2))',False,'tuple')
    def test_selective(self):
        self.code('addm //math// assert(from #math# use {function("sqrt",(25,))}==5) assert(from #math# use {pi}>3) math.init() assert(math.sqrt(36)==6)')
        self.code('addm //math// math.sqrt(25)',False,'not initialized')
    def test_custom_lazy(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d);(p/'custom.lmno').write_text('addm //lumlan// lumlan.init() var bad=1/0 var factor:(const int)=3 lumlan.defin("f",(x:(int)),int):{return x*factor}');(p/'main.lmno').write_text('addm //custom// assert(from #custom# use {function("f",(7,))}==21)');r=self.cli(p/'main.lmno');self.assertEqual(r.returncode,0,r.stderr)
    def test_lazy_state(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d);(p/'counter.lmno').write_text('addm //lumlan// lumlan.init() var n:(global int)=0 lumlan.defin("inc",(),int):{n++ return n}');(p/'main.lmno').write_text('addm //counter// as //a// addm //counter// as //b// assert(from #a# use {function("inc",())}==1) assert(from #b# use {function("inc",())}==1) a.init() assert(b.inc()==1) assert(from #a# use {function("inc",())}==2)');r=self.cli(p/'main.lmno');self.assertEqual(r.returncode,0,r.stderr)
    def test_filemgr(self):
        with tempfile.TemporaryDirectory() as d:
            import json
            path=json.dumps(str(Path(d)/'data.txt').replace('\\','/'))
            self.code('addm //filemgr// var p='+path+' assert(from #filemgr# use {function("exists",(p,))}==FALSE) filemgr.init() filemgr.create(p) assert(filemgr.write(p,"abc")==3) filemgr.append(p,"d") assert(filemgr.read(p)=="abcd") assert(filemgr.size(p)==4) filemgr.writebytes(p,[0,255]) assert(filemgr.readbytes(p)==bytes([0,255])) filemgr.delete(p) assert(NOT filemgr.exists(p))')
    def test_website(self):self.code('addm //lumWebsite// as //lw// lw.init() var e=lw.text("hello") assert(e.content=="hello")')
if __name__=='__main__':unittest.main()
