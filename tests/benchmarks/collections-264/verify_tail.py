"""COW tail candidate must preserve R2 memory and speed, including dictionary snapshots."""
import json, sys
from pathlib import Path
perf,ram=(json.loads(Path(p).read_text()) for p in sys.argv[1:3])
for mode,label in (('1','OVM'),('0','GVM'),('typed','TVM')):
 before=perf[mode]['total_12']['baseline'];after=perf[mode]['total_12']['candidate']
 print(label,'12-workload median ms',before,after)
 assert after<=before*1.15+0.5,(label,'runtime slowdown',before,after)
 before=perf[mode]['medians']['baseline']['snapshot'];after=perf[mode]['medians']['candidate']['snapshot']
 print(label,'dictionary snapshot median ms',before,after)
 assert after<=before*1.20+0.25,(label,'dictionary snapshot slowdown',before,after)
 for case in ('repeat','concat','benchmark12','cow_workers'):
  peak=ram[label][case]['median'];before,after=peak['base']['mib'],peak['candidate']['mib']
  print(label,case,'peak MiB',before,after)
  if case=='cow_workers':assert after<=before*0.70,(label,'insufficient worker RAM reduction',before,after)
  else:assert after<=before*1.15+1,(label,case,'RAM regression',before,after)
print('TAIL_GATES_OK')
