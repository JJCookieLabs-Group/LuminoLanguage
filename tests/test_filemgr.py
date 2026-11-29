import json
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from lumino import Runtime, Parser, LuminoError
from native_filemgr import FUNCTIONS


class FileManagerTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.base = Path(self.temp.name)
        self.rt = Runtime(self.base)
        self.run_code('addm //filemgr// filemgr.init()')

    def run_code(self, code):
        self.rt.run(Parser(code).seq())

    def call(self, name, *args):
        args = ','.join(json.dumps(a, ensure_ascii=False) for a in args)
        return self.rt.ev(Parser(f'from #filemgr# use {{function("{name}",[{args}])}}').expr(), self.rt.root)

    def test_all_exports(self):
        module = self.rt.root.get('filemgr')
        self.assertEqual(len(FUNCTIONS), 34)
        self.assertEqual({n for n in module.funcs if not n.startswith('_')}, set(FUNCTIONS))

    def test_text(self):
        p = str(self.base/'text.txt')
        self.assertFalse(self.call('exists', p))
        self.assertIsNone(self.call('create', p))
        self.assertTrue(self.call('exists', p))
        self.assertEqual(self.call('write', p, 'Bonjour é\n'), 10)
        self.assertEqual(self.call('append', p, '世界'), 2)
        self.assertEqual(self.call('read', p), 'Bonjour é\n世界')
        self.assertEqual(self.call('readlines', p), ['Bonjour é', '世界'])
        self.assertEqual(self.call('writelines', p, ['a', 'b']), 4)
        self.assertEqual(self.call('size', p), 4)
        self.assertEqual(self.call('read', p), 'a\nb\n')
        self.assertTrue(self.call('isfile', p))
        self.assertFalse(self.call('isdir', p))
        self.assertFalse(self.call('islink', p))
        self.assertIsNone(self.call('delete', p))
        self.assertFalse(self.call('exists', p))

    def test_binary(self):
        p = str(self.base/'bytes.bin')
        self.assertEqual(self.call('writebytes', p, [0, 255, 65]), 3)
        self.assertEqual(self.call('appendbytes', p, [128]), 1)
        self.assertEqual(self.call('readbytes', p), b'\x00\xffA\x80')
        with self.assertRaises(TypeError): self.call('writebytes', p, 10)
        self.assertEqual(self.call('readbytes', p), b'\x00\xffA\x80')
        self.run_code(f'var payload:(bytes)=filemgr.readbytes({json.dumps(p)})')
        self.assertEqual(self.rt.root.get('payload'), b'\x00\xffA\x80')

    def test_directories_and_transfer(self):
        d = self.base/'dir'
        self.call('mkdir', str(d))
        self.assertTrue(self.call('isdir', str(d)))
        src = d/'a.txt'; cp = d/'b.txt'; moved = self.base/'moved.txt'; renamed = self.base/'renamed.txt'
        self.call('write', str(src), 'abc')
        self.assertEqual(self.call('copy', str(src), str(cp)), str(cp))
        self.assertEqual(self.call('listdir', str(d)), ['a.txt','b.txt'])
        self.assertEqual(self.call('move', str(cp), str(moved)), str(moved))
        self.assertEqual(self.call('rename', str(moved), str(renamed)), str(renamed))
        self.assertFalse(self.call('exists', str(moved)))
        tree = self.base/'tree'
        self.assertEqual(self.call('copytree', str(d), str(tree)), str(tree))
        self.assertEqual(self.call('read', str(tree/'a.txt')), 'abc')
        self.assertEqual(self.call('glob', str(d), '*.txt'), [str(src)])
        self.assertEqual(self.call('glob', str(self.base), '**/a.txt'), sorted([str(src),str(tree/'a.txt')]))
        self.call('delete', str(src)); self.call('rmdir', str(d))
        self.assertFalse(d.exists())

    def test_paths_and_metadata(self):
        p = self.base/'data.tar.gz'
        self.call('create', str(p))
        self.assertEqual(self.call('basename',str(p)), 'data.tar.gz')
        self.assertEqual(self.call('dirname',str(p)),str(self.base))
        self.assertEqual(self.call('extension',str(p)),'.gz')
        self.assertEqual(self.call('stem',str(p)),'data.tar')
        self.assertEqual(self.call('join',str(self.base),'data.tar.gz'),str(p))
        self.assertEqual(self.call('absolute','test.txt'),str(Path.cwd()/'test.txt'))
        self.assertEqual(self.call('resolve',str(self.base/'..'/'example')),str(self.base.parent.resolve()/'example'))
        self.assertEqual(self.call('cwd'),str(Path.cwd()))
        self.assertTrue(self.call('isabsolute',str(p)))
        self.assertFalse(self.call('isabsolute','file.txt'))
        self.assertEqual(self.call('modified',str(p)),p.stat().st_mtime)
        self.assertEqual(self.call('accessed',str(p)),p.stat().st_atime)

    def test_errors_and_no_overwrite(self):
        p = self.base/'first'; q = self.base/'second'
        self.call('write',str(p),'first'); self.call('write',str(q),'second')
        for name in ('copy','move','rename'):
            with self.subTest(name=name):
                with self.assertRaises(FileExistsError): self.call(name,str(p),str(q))
        self.assertEqual(q.read_text(),'second')
        self.assertEqual(p.read_text(),'first')
        self.run_code(f'var caught:(bool)=FALSE try:{{filemgr.create({json.dumps(str(p))})}} except (FileExistsError):{{caught=TRUE}}')
        self.assertTrue(self.rt.root.get('caught'))
        self.run_code(f'var caught2:(bool)=FALSE try:{{filemgr.rmdir({json.dumps(str(self.base))})}} except () :{{caught2=TRUE}}')
        self.assertTrue(self.rt.root.get('caught2'))

    def test_initialization_and_native_visibility(self):
        rt = Runtime(self.base)
        rt.run(Parser('addm //filemgr//').seq())
        with self.assertRaises(LuminoError): rt.run(Parser('filemgr.cwd()').seq())
        with self.assertRaises(LuminoError): rt.run(Parser('addm //_native_filemgr//').seq())


if __name__ == '__main__': unittest.main()
