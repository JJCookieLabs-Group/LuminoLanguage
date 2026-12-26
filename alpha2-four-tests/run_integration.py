"""Cross-feature worker+channel+COW alias compatibility on bounded pools."""
import os,pathlib,subprocess,sys
engine=pathlib.Path(sys.argv[1]).resolve()
source=pathlib.Path(__file__).with_name("integration.lmno").resolve()
for mode in ("1","0"):
 for capacity in ("1","2","4"):
  for trial in range(3):
   p=subprocess.run([str(engine),str(source)],env=dict(os.environ,LUMINO_LEGACY="0",LUMINO_VM=mode,LUMINO_MULTITASKS_POOL_SIZE=capacity),capture_output=True,encoding="utf-8",timeout=30)
   assert p.returncode==0 and "FOUR_FEATURE_INTEGRATION_OK" in p.stdout,(mode,capacity,trial,p.returncode,p.stdout,p.stderr)
   print("FOUR_FEATURE_PASS",mode,capacity,trial,flush=True)
print("FOUR_FEATURE_COMPLETE 18",flush=True)
