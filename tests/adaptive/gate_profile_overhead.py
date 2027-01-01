"""Normal (unprofiled) VM benchmark gate; no profile counters in timing runs."""
import json,sys
report=json.load(open(sys.argv[1],encoding="utf-8"))
for mode,label in (("1","OptVM"),("0","GenVM"),("typed","TypVM")):
    row=report[mode]["total_12"]
    base,after=row["baseline"],row["candidate"]
    print(f"{label} normal: {base:.3f} -> {after:.3f} ms ({after/base:.3f}x)")
    assert after<=base*1.15+0.25, (label,base,after)
print("PROFILE_DISABLED_OVERHEAD_OK")
