import json, sys
from pathlib import Path
p=json.loads(Path(sys.argv[1]).read_text())
d=json.loads(Path(sys.argv[2]).read_text())
baseline,candidate=p["total"]["baseline"],p["total"]["candidate"]
print(f"General benchmark: {baseline:.3f} -> {candidate:.3f} ms")
print(f"Duel speed ratio: {d['speedups']['total']:.3f}")
assert candidate <= baseline*0.95, "general benchmark must improve by at least 5%"
assert d["speedups"]["total"] >= 1/1.15, "original duel must not regress by more than 15%"
