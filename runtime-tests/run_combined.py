"""Probe all three runtime improvements in the same reused or fresh worker."""
import os,pathlib,subprocess,sys
engine=pathlib.Path(sys.argv[1]).resolve()
source=pathlib.Path(__file__).with_name("combined.lmno").resolve()
for mode in ("1","0"):
 for reuse in ("1","0"):
  for trial in range(3):
   p=subprocess.run([str(engine),str(source)],env=dict(os.environ,LUMINO_LEGACY="0",LUMINO_VM=mode,LUMINO_MULTITASKS_POOL_SIZE="1",LUMINO_MULTITASKS_RUNTIME_REUSE=reuse),capture_output=True,encoding="utf-8",timeout=30)
   assert p.returncode==0 and "RUNTIME_CONTROL_COMBINED_OK" in p.stdout,(mode,reuse,trial,p.returncode,p.stdout,p.stderr)
   print("RUNTIME_CONTROL_PASS",mode,reuse,trial,flush=True)
print("RUNTIME_CONTROL_COMPLETE 12",flush=True)
