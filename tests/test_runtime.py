import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from lumino import Runtime, Parser, LuminoError

class RuntimeTests(unittest.TestCase):
    def run_code(self,code,rt=None):
        rt=rt or Runtime()
        rt.run(Parser(code).seq()); return rt
    def cli(self,*args,stdin=None):
        return subprocess.run([sys.executable,str(ROOT/'lumino.py'),*map(str,args)],cwd=ROOT,input=stdin,text=True,capture_output=True,timeout=10)
    def test_examples(self):
        for name in ('test','modules','interpolation','advanced','classes','custom_module'):
            with self.subTest(name=name):
                p=self.cli(ROOT/'examples'/f'{name}.lmno'); self.assertEqual(p.returncode,0,p.stderr)
    def test_guess(self):
        p=self.cli('check','examples/guess.lmno'); self.assertEqual(p.returncode,0,p.stderr)
    def test_constant(self):
        for statement in ('x=2','x++','x+=2','x.del()'):
            with self.subTest(statement=statement):
                with self.assertRaisesRegex(LuminoError,'constant'): self.run_code('var x:(const int)=1\n'+statement)
    def test_const_requires_value(self):
        with self.assertRaisesRegex(LuminoError,'initialization'): self.run_code('var x:(const int)')
    def test_conflicting_modifiers(self):
        with self.assertRaisesRegex(LuminoError,'modifiers'): self.run_code('var x:(tmp global int)=1')
    def test_temp_scope(self):
        for syntax in ('var x(tmp int)=1','var x:(tmp int)=1'):
            with self.subTest(syntax=syntax):
                rt=self.run_code('if (TRUE):{'+syntax+'}')
                with self.assertRaisesRegex(LuminoError,'undefined'): rt.root.get('x')
    def test_temp_closure(self):
        rt=self.run_code('addm //lumlan// lumlan.init() lumlan.defin("f",[],any):{var x:(tmp int)=4 return lambda():x} var fn:(any)=function("f",[])')
        with self.assertRaisesRegex(LuminoError,'undefined'): self.run_code('fn()',rt)
    def test_byte_char(self):
        for code in ('var x:(byte)=256','var x:(byte)=-1','var x:(char)="ab"'):
            with self.subTest(code=code):
                with self.assertRaises(LuminoError): self.run_code(code)
    def test_arbitrary_precision_int(self):
        rt=self.run_code('var x:(int)=2**20000 var y:(int)=-x var z=x*x var n:(int)=18446744073709551616 n++')
        self.assertEqual(rt.root.get('x'),2**20000)
        self.assertEqual(rt.root.get('y'),-(2**20000))
        self.assertEqual(rt.root.get('z'),2**40000)
        self.assertEqual(rt.root.get('n'),2**64+1)
        self.assertEqual(rt.root.types['z'],'int')
        literal='9'*1000
        rt=self.run_code('var x:(int)='+literal+' var out="\\f{x}"')
        self.assertEqual(rt.root.get('out'),literal)
    def test_removed_long_type(self):
        with self.assertRaisesRegex(LuminoError,'unknown type long'):
            self.run_code('var x:(long)=1')
    def test_inference(self):
        with self.assertRaisesRegex(LuminoError,'expected int'): self.run_code('var x=2 x="no"')
    def test_removed_syntax(self):
        for code in ('var x:(list)=[]','var x=8//2','var x=1&2','var x=1|2','var x=~1','var x=1<<2','var x=1>>2','var x=(TRUE ? 1 : 2)','range(3)','repeat (3):{pass}','do:{pass} while (FALSE)','while (TRUE):{break}','while (TRUE):{continue}','break:<"foo">','from <"f"> return 1','lumlan.defin(name:(string)="f",[],return:(void)):{pass}'):
            with self.subTest(code=code):
                with self.assertRaises(LuminoError): Parser(code).seq()
    def test_new_operators(self):
        rt=self.run_code('var a=7/%3 var b=-7/%3 var c=5 BAND 3 var d=5 BOR 3 var e=5 XOR 3 var f=BNOT 5 var g=3 LSHIFT 4 var h=48 RSHIFT 4 var i=1 BOR 2 BAND 4')
        self.assertEqual([rt.root.get(x) for x in 'abcdefghi'],[2,-3,1,7,6,-6,48,3,1])
    def test_targeted_loops(self):
        rt=self.run_code('var n=0 for (i:(int)=0,i<3,i++):{while (TRUE):{n++ continue:<"for">} n+=100} var m=0 while (TRUE):{for (i:(int)=0,i<3,i++):{m++ break:<"while">}} var k=0 for (i:(int) in [1,2,3]):{k++ break:<"for">}')
        self.assertEqual([rt.root.get(x) for x in 'nmk'],[3,1,1])
    def test_return_and_calls(self):
        rt=self.run_code('addm //lumlan// lumlan.init() lumlan.defin(name:(string)="add",[a:(int),b:(int)],return:(int)):{return a+b} var result:(int)=function("add",[2,3]) lumlan.defin(name:(string)="f",[],return:(VOID)):{return} lumlan.defin(name:(string)="g",[],return):{return} function("f",[]) function("g",[])')
        self.assertEqual(rt.root.get('result'),5)
        with self.assertRaisesRegex(LuminoError,'call named functions'): self.run_code('add(1,2)',rt)
    def test_loop_target_cannot_escape_function(self):
        with self.assertRaisesRegex(LuminoError,'not inside this function'):
            self.run_code('addm //lumlan// lumlan.init() lumlan.defin("f",[],VOID):{break:<"while">} while (TRUE):{function("f",[])}')
    def test_global(self):
        rt=self.run_code('addm //lumlan// lumlan.init() lumlan.defin("f",[],VOID):{var x:(global const int)=3} function("f",[])');self.assertEqual(rt.root.get('x'),3)
    def test_custom_module_alias(self):
        with tempfile.TemporaryDirectory() as d:
            (Path(d)/'custom.lmno').write_text('var x:(int)=1',encoding='utf-8')
            rt=self.run_code('addm //custom// as //a// addm //custom// as //b// a.init() var n=from #b# use {x}',Runtime(d));self.assertEqual(rt.root.get('n'),1);self.assertIs(rt.root.get('a'),rt.root.get('b'))
    def test_module_circular(self):
        with tempfile.TemporaryDirectory() as d:
            (Path(d)/'a.lmno').write_text('addm //b// b.init()');(Path(d)/'b.lmno').write_text('addm //a// a.init()')
            with self.assertRaisesRegex(LuminoError,'circular'): self.run_code('addm //a// a.init()',Runtime(d))
    def test_repl(self):
        p=self.cli(stdin='var x:(const int)=5\nx*2\nx=4\nx\nexit()\n');self.assertEqual(p.returncode,0,p.stderr);self.assertIn('10',p.stdout);self.assertIn('constant',p.stderr);self.assertIn('>>> 5',p.stdout)
    def test_exit(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/'exit.lmno';p.write_text('exit(7)');self.assertEqual(self.cli(p).returncode,7)
    def test_new(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/'new project';self.assertEqual(self.cli('new',p).returncode,0);self.assertEqual(self.cli(p/'main.lmno').stdout,'Hello World!\n');self.assertNotEqual(self.cli('new',p).returncode,0)
    def test_docs(self): self.assertEqual(self.cli('docs').returncode,0)
    def test_interpolation(self):
        rt=self.run_code(r'var x=2 var msg="\f{x*2}" var literal="\\f{x}"'); self.assertEqual(rt.root.get('msg'),'4');self.assertEqual(rt.root.get('literal'),r'\f{x}')
    def test_assert(self):
        with self.assertRaisesRegex(LuminoError,'bad'): self.run_code('assert(FALSE,"bad")')
    def test_enum(self):
        rt=self.run_code('enum State:{ON,OFF} var n=State.OFF.index');self.assertEqual(rt.root.get('n'),1)
if __name__=='__main__': unittest.main()
