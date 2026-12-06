"""Build a native LPM package using the compiled LPM. Python is build-only."""
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

lpm, plugin, output = (Path(s).resolve() for s in sys.argv[1:4])
output.mkdir(parents=True, exist_ok=True)
with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    shutil.copy2(plugin, work / plugin.name)
    (work / 'package.json').write_text(json.dumps({'format':'lmpkg-2','name':'lumWebsite','version':'1.0.0','dependencies':{}}), encoding='utf-8')
    subprocess.run([str(lpm), 'build'], cwd=work, check=True)
    package = next(work.glob('*.lmpkg'))
    shutil.copy2(package, output / package.name)
