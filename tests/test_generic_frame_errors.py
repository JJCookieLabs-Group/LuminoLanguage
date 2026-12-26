#!/usr/bin/env python3
"""Compare exact errors and visible mutations of original vs Generic frame candidate."""
import os,subprocess,sys,tempfile
from pathlib import Path
bins=[Path(a).resolve() for a in sys.argv[1:3]]
cases={
"uninitialized":'''function f(;return:(VOID)):{
 var v:(int)
 list items=[]
 items.append(v)
}
f()''',
"typed_append":'''function f(;return:(VOID)):{
 list items:(int)=[1,2]
 items.append("bad")
}
f()''',
"empty_pop":'''function f(;return:(any)):{
 list items=[]
 return items.pop()
}
f()''',
"bad_index":'''function f(;return:(any)):{
 list items=[1,2]
 var b:(lst)=items.copy()
 return b[5]
}
f()''',
"bad_sort":'''function f(;return:(lst)):{
 list items=[1,"x"]
 items.sort()
 return items
}
f()''',
"return_contract":'''function f(;return:(int)):{
 list items=[1,2]
 items.append(3)
 return items
}
f()''',
"each_type":'''function f(;return:(lst)):{
 list items=[1,"x"]
 list result=[]
 for(v:(int) in items):{result.append(v)}
 return result
}
f()''',
"each_receiver":'''function f(;return:(lst)):{
 list items=[1]
 var result:(lst)
 for(v:(int) in items):{result.append(v)}
 return result
}
f()''',
"search_division_zero":'''function f(;return:(int)):{
 for(var i:(int)=0,i<5,i++):{
    if(10/%i>3):{return i}
 }
 return -1
}
f()''',
"search_uninitialized_return":'''function f(;return:(int)):{
 var missing:(int)
 for(var i:(int)=0,i<5,i++):{
    if(i>2):{return missing}
 }
 return -1
}
f()''',
"count_iterator_type":'''function f(;return:(int)):{
 list items=[1,"x"]
 var total:(int)=0
 for(v:(int) in items):{
    if(v in [1,2]):{total++}
 }
 return total
}
f()''',
"partial_mutation":'''addm //Console//
Console.init()
list items=[1]
var calls:(int)=0
function f(items:(lst);return:(any)):{
 calls++
 items.append(3)
 return items[20]
}
try:{f(items)}except():{Console.println(calls," ",items)}''',
}
with tempfile.TemporaryDirectory() as td:
 for name,src in cases.items():
  p=Path(td)/f'{name}.lmno';p.write_text(src,encoding='utf-8')
  for vm,loc,clvs in [('0','0','1'),('1','0','1'),('1','1','1'),('0','0','0')]:
   records=[]
   for exe in bins:
    q=subprocess.run([str(exe),str(p)],env=dict(os.environ,LUMINO_LEGACY='0',LUMINO_VM=vm,LUMINO_LVM_LOCAL=loc,LUMINO_CLVS=clvs),capture_output=True,encoding='utf-8',timeout=15)
    records.append((q.returncode,q.stdout,q.stderr))
   assert records[0]==records[1],(name,vm,loc,clvs,records)
 print(f'{len(cases)} exact function diagnostics/mutation cases passed in all four modes')
