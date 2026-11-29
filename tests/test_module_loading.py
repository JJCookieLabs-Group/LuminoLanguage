import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from lumino import Runtime, Parser, LuminoError


class ModuleLoadingTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.base = Path(temp.name)
        self.rt = Runtime(self.base)

    def run_code(self, code):
        self.rt.run(Parser(code).seq())

    def module(self, name, source):
        (self.base / (name + '.lmno')).write_text(source, encoding='utf-8')

    def test_registration_does_not_parse(self):
        self.module('broken', '@')
        self.run_code('addm //broken//')
        self.assertFalse(self.rt.root.get('broken').ready)
        with self.assertRaises(LuminoError):
            self.run_code('broken.init()')

    def test_selective_standard(self):
        self.run_code('addm //math// as //m// var x=from #m# use {function("sqrt",[25])} var p=from #m# use {pi}')
        m = self.rt.root.get('m')
        self.assertEqual(self.rt.root.get('x'), 5.0)
        self.assertAlmostEqual(self.rt.root.get('p'), 3.141592653589793)
        self.assertFalse(m.ready)
        self.assertEqual(m.funcs, {})
        with self.assertRaisesRegex(LuminoError, 'not initialized'):
            self.run_code('m.sqrt(25)')
        self.run_code('m.init() var y=m.sqrt(36)')
        self.assertTrue(m.ready)
        self.assertIn('cos', m.funcs)
        self.assertEqual(self.rt.root.get('y'), 6.0)

    def test_selective_dependencies_and_unrelated_declaration(self):
        self.module('custom', 'addm //lumlan// lumlan.init() var factor:(const int)=3 var unrelated=1/0 lumlan.defin("helper",[x:(int)],int):{return x*factor} lumlan.defin("calc",[x:(int)],int):{return function("helper",[x])+1}')
        self.run_code('addm //custom// var result=from #custom# use {function("calc",[7])}')
        self.assertEqual(self.rt.root.get('result'), 22)
        self.assertEqual(self.rt.root.get('custom').funcs, {})
        with self.assertRaises(LuminoError):
            self.run_code('custom.init()')
        self.assertFalse(self.rt.root.get('custom').ready)

    def test_temporary_state_and_full_state(self):
        self.module('counter', 'addm //lumlan// lumlan.init() var count:(global int)=0 lumlan.defin("inc",[],int):{count++ return count}')
        self.run_code('addm //counter// as //a// addm //counter// as //b// var x=from #a# use {function("inc",[])} var y=from #b# use {function("inc",[])}')
        self.assertEqual((self.rt.root.get('x'), self.rt.root.get('y')), (1, 1))
        self.assertIs(self.rt.root.get('a'), self.rt.root.get('b'))
        self.run_code('a.init() var z=from #b# use {function("inc",[])} b.init() var w=b.inc()')
        self.assertEqual((self.rt.root.get('z'), self.rt.root.get('w')), (1, 2))
        self.assertTrue(self.rt.root.get('b').ready)

    def test_selective_filemgr(self):
        path = json.dumps(str(self.base / 'a.txt'))
        self.run_code(f'addm //filemgr// from #filemgr# use {{function("write",[{path},"hello"])}} var text=from #filemgr# use {{function("read",[{path}])}}')
        self.assertEqual(self.rt.root.get('text'), 'hello')
        self.assertFalse(self.rt.root.get('filemgr').ready)
        self.assertEqual(self.rt.root.get('filemgr').funcs, {})

    def test_error_cleanup_and_private_members(self):
        self.module('custom', 'var _private=1 var bad=1/0 var good=4')
        self.run_code('addm //custom//')
        for member in ('bad', '_private', 'unknown'):
            with self.assertRaises(LuminoError):
                self.run_code('from #custom# use {' + member + '}')
            self.assertFalse(self.rt.loading)
        self.run_code('var x=from #custom# use {good}')
        self.assertEqual(self.rt.root.get('x'), 4)

    def test_imperative_module_requires_full_init(self):
        self.module('custom', 'var x=1 x++')
        self.run_code('addm //custom//')
        with self.assertRaisesRegex(LuminoError, 'requires .init'):
            self.run_code('from #custom# use {x}')
        self.run_code('custom.init() var n=from #custom# use {x}')
        self.assertEqual(self.rt.root.get('n'), 2)

    def test_circular_selective_dependency(self):
        self.module('custom', 'var a:(any)=b var b:(any)=a')
        self.run_code('addm //custom//')
        with self.assertRaisesRegex(LuminoError, 'circular dependency'):
            self.run_code('from #custom# use {a}')
        self.assertFalse(self.rt.loading)


if __name__ == '__main__':
    unittest.main()
