"""Drive the actual Lumino debugger CLI; never simulate debugger state."""
from pathlib import Path
import json, os, queue, subprocess, sys, tempfile, threading

exe=Path(sys.argv[1]).resolve()
prefix="LUMINO_DEBUG "
env=dict(os.environ,LUMINO_LEGACY="0")
class Debug:
    def __init__(self,path):
        self.p=subprocess.Popen([str(exe),"--debug",str(path)],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,encoding="utf-8",errors="replace",env=env)
        self.events=queue.Queue()
        self.errors=[]
        def read():
            for line in self.p.stderr:
                if line.startswith(prefix):self.events.put(json.loads(line[len(prefix):]))
                else:self.errors.append(line)
            self.events.put(None)
        self.reader=threading.Thread(target=read,daemon=True);self.reader.start()
    def event(self,name):
        item=self.events.get(timeout=8)
        assert item is not None and item["event"]==name,(name,item,self.errors)
        return item
    def send(self,s):
        self.p.stdin.write(s+"\n");self.p.stdin.flush()
    def stopped(self,line,depth=None):
        e=self.event("stopped");assert e["line"]==line,e
        if depth is not None:assert e["depth"]==depth,e
        return e
    def end(self,code=0):
        e=self.event("exited");assert e["code"]==code,e
        assert self.p.wait(timeout=8)==code
        return self.p.stdout.read()
    def close(self):
        if self.p.poll() is None:self.p.kill();self.p.wait(timeout=5)
        self.p.stdin.close();self.p.stdout.close();self.p.stderr.close()
    def __enter__(self):return self
    def __exit__(self,*args):self.close()
source='''addm //Console//
Console.init()
var x:(int)=3
function twice(n:(int); return:(int)):{
    var local:(int)=n*2
    return local
}
var y:(int)=twice(x)
x=y+1
for(var i:(int)=0,i<2,i++):{
    x+=1
}
Console.println(x)
'''
with tempfile.TemporaryDirectory() as d:
    p=Path(d)/"main.lmno";p.write_text(source,encoding="utf-8")
    with Debug(p) as dbg:
        assert dbg.event("ready")["version"]==1
        dbg.send("breakpoints 8 11 999")
        assert dbg.event("breakpoints")["lines"]==[8,11]
        dbg.send("stepIn");assert dbg.stopped(1,0)["reason"]=="entry"
        dbg.send("continue")
        e=dbg.stopped(8,0);assert e["reason"]=="breakpoint"
        assert {v["name"]:v["value"] for v in e["variables"]}["x"]=="3"
        dbg.send("stepIn");e=dbg.stopped(5,1)
        assert e["frames"][0]["name"]=="twice" and e["frames"][1]["line"]==8
        assert {v["name"]:v["value"] for v in e["variables"]}["n"]=="3"
        assert {v["name"]:v["value"] for v in e["frames"][1]["variables"]}["x"]=="3"
        dbg.send("next");e=dbg.stopped(6,1)
        assert {v["name"]:v["value"] for v in e["variables"]}["local"]=="6"
        dbg.send("stepOut");e=dbg.stopped(9,0)
        assert {v["name"]:v["value"] for v in e["variables"]}["y"]=="6"
        dbg.send("continue");dbg.stopped(11,0)
        dbg.send("continue");dbg.stopped(11,0)
        dbg.send("continue");assert dbg.end()=="9\n"
    with Debug(p) as dbg:
        dbg.event("ready");dbg.send("breakpoints 8");dbg.event("breakpoints");dbg.send("continue");dbg.stopped(8)
        dbg.send("next");dbg.stopped(9,0)
        dbg.send("terminate");assert dbg.end()==""
    # Inspect packed and nested values without touching program state.
    p.write_text('addm //Console//\nConsole.init()\nlist vec:(int)=[1,2,3]\nlist nested:(any)=[vec,[4,5]]\nConsole.println(vec[0]+nested[1][1])\n',encoding="utf-8")
    with Debug(p) as dbg:
        dbg.event("ready");dbg.send("breakpoints 5");dbg.event("breakpoints");dbg.send("continue")
        e=dbg.stopped(5)
        vals={v["name"]:v for v in e["variables"]}
        assert [x["value"] for x in vals["vec"]["children"]]==["1","2","3"],vals
        assert vals["nested"]["children"][1]["children"][1]["value"]=="5",vals
        dbg.send("continue");assert dbg.end()=="6\n"
    p.write_text("function f(; return:(int)):{",encoding="utf-8")
    with Debug(p) as dbg:
        assert dbg.end(1)==""
        assert "LuminoError" in "".join(dbg.errors)
    p.write_text('addm //Console//\nConsole.init()\nConsole.question("prompt")\n',encoding="utf-8")
    with Debug(p) as dbg:
        dbg.event("ready");dbg.send("continue");assert dbg.end(1)==""
        assert "console input unavailable in debug mode" in "".join(dbg.errors)
    # Imported module statements have overlapping line numbers but must not
    # appear as main-source stops.
    (Path(d)/"other.lmno").write_text('function work(; return:(int)):{\n    return 17\n}\n',encoding="utf-8")
    p.write_text('addm //Console, other//\n#[Console, other]#.init()\nvar x:(int)=other.work()\nConsole.println(x)\n',encoding="utf-8")
    with Debug(p) as dbg:
        dbg.event("ready");dbg.send("breakpoints 3");dbg.event("breakpoints");dbg.send("continue");dbg.stopped(3)
        dbg.send("stepIn");dbg.stopped(4)
        dbg.send("continue");assert dbg.end()=="17\n"
print("NATIVE_DEBUG_PROTOCOL_OK")
