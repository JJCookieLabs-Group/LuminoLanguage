"""Require substantial real memory reduction and preserve R7 paired speed."""
import json, sys
from pathlib import Path
perf,ram=(json.loads(Path(p).read_text()) for p in sys.argv[1:3])
for mode,label in (('1','OVM'),('0','GVM'),('typed','TVM')):
 before=perf[mode]['total_12']['baseline'];after=perf[mode]['total_12']['candidate']
 print(label,'12-workload median ms',before,after)
 assert after<=before*1.15+0.5,(label,'runtime slowdown',before,after)
 for case in ('repeat','concat'):
  peak=ram[label][case]['median'];before,after=peak['base']['mib'],peak['candidate']['mib']
  print(label,case,'peak MiB',before,after)
  assert after<=before*0.80,(label,case,'insufficient RAM reduction',before,after)
 peak=ram[label]['benchmark12']['median'];before,after=peak['base']['mib'],peak['candidate']['mib']
 assert after<=before*1.15+1,(label,'general benchmark RAM regression',before,after)
print('RAM_GATES_OK')
