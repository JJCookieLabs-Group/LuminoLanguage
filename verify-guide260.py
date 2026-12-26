import re,sys,os,subprocess,tempfile
from pathlib import Path
exe=Path(sys.argv[1]).resolve(); md=Path(__file__).with_name('Guide-Lumino-2.6.0.md').read_text(); ptn=r'```lmno\n(.*?)\n```'; blocks=re.findall(ptn,md,re.S); fail=[]
for i,code in enumerate(blocks,1):
 with tempfile.TemporaryDirectory() as td:
  path=Path(td)/'main.lmno'; path.write_text(code,encoding='utf-8'); (Path(td)/'calculs.lmno').write_text('function double(x:(int);return:(int)):{return x*2}\n')
  p=subprocess.run([str(exe),str(path)],cwd=td,env=dict(os.environ,LUMINO_LEGACY='0',LUMINO_VM='1',LUMINO_LVM_LOCAL='1'),input='Julien\n',text=True,capture_output=True,timeout=10)
  if p.returncode!=0: print(f'FAIL {i}: {p.stderr.strip()}\n{code}\n'); fail.append(i)
print(f'{len(blocks)-len(fail)}/{len(blocks)} executable Lumino snippets passed (strict mode).')
if fail: sys.exit(1)
