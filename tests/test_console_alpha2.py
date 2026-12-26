import os,pathlib,subprocess,sys,tempfile
exe=pathlib.Path(sys.argv[1]).resolve()
env=dict(os.environ,LUMINO_LEGACY="0")
def run(src,stdin="",files=None,mode="1"):
    with tempfile.TemporaryDirectory() as d:
        path=pathlib.Path(d)/"test.lmno";path.write_text(src,encoding="utf-8")
        for name,content in (files or {}).items():(path.parent/name).write_text(content,encoding="utf-8")
        return subprocess.run([str(exe),str(path)],input=stdin,encoding="utf-8",stdout=subprocess.PIPE,stderr=subprocess.PIPE,env=dict(env,LUMINO_VM=mode),timeout=10)
source=r'''
addm //Console//
Console.init()
var n:(int)
Console.print("Number: ")
Console.scan(n)
var x:(string)=Console.question("Name: ")
assert(n==42 AND x=="Julien")
Console.printf("%s %d %.2f %04d %% %b\n",x,n,1.25,7,TRUE)
Console.println("line")
Console.color("orange")
Console.color((255,140,0))
Console.colorReset()
Console.clear()
Console.print("abc")
Console.delete(1)
Console.println("!")
Console.lumino()
'''
r=run(source,"42\nJulien\n");assert r.returncode==0,r.stderr
assert "Number: Name: Julien 42 1.25 0007 % TRUE\nline\n" in r.stdout,r.stdout
assert "              #\n              ###\n          ########\n      ###########     #\n   ############     ###\n  ##########     #######\n  #######     ##########\n   #####    ##########\n     ###   #######\n       #   ####\n            #\n\n       L U M I N O\n" in r.stdout,r.stdout
assert "\x1b" not in r.stdout,"redirected stdout contains ANSI"
for source in ['addm //lumlan//\nlumlan.init()', 'function("x",())','function noSeparator(a:(int),return:(int)):{return a}', 'addm //Console//\nConsole.init()\nConsole.printf("%d","x")']:
    r=run(source);assert r.returncode!=0,source
print("Console output, scan, question, formatting, exact logo, invalid formats and old syntax rejection passed")

# Named Unicode/spaced extensions use the target module, never the caller.
files={
    "mon_fichier.lmno": '''addm //pkgExtension//
pkgExtension.init()
pkgExtension.defin("du unicode! 中文 é",(),return:(int)):{return 42}
pkgExtension.defin("_secret",(),return:(int)):{return 7}
function ordinary(; return:(int)):{return 5}
''',
    "autre.lmno": '''addm //pkgExtension//
pkgExtension.init()
pkgExtension.defin("du unicode! 中文 é",(),return:(int)):{return 99}
'''
}
source='''addm //mon_fichier, autre, pkgExtension//
#[mon_fichier, autre, pkgExtension]#.init()
pkgExtension.defin("du unicode! 中文 é",(),return:(int)):{return 123}
assert(mon_fichier.pkgExtension.method("du unicode! 中文 é",())==42)
assert(autre.pkgExtension.method("du unicode! 中文 é",())==99)
assert(pkgExtension.method("du unicode! 中文 é",())==123)
assert(mon_fichier.ordinary()==5)
var errors:(int)=0
try:{mon_fichier.pkgExtension.method("_secret",())}except():{errors++}
try:{mon_fichier.pkgExtension.method("ordinary",())}except():{errors++}
try:{mon_fichier.pkgExtension.method("missing",())}except():{errors++}
assert(errors==3)
'''
for mode in ("1","0"):
    r=run(source,files=files,mode=mode);assert r.returncode==0,r.stderr
r=run('addm //mon_fichier//\nmon_fichier.init()\nmon_fichier.#"du unicode! 中文 é"#()',files=files)
assert r.returncode!=0 and "quoted member syntax removed" in r.stderr,r.stderr
r=run('addm //mon_fichier//\nmon_fichier.pkgExtension.method("du unicode! 中文 é",())',files=files)
assert r.returncode!=0,r.stderr
print("Module-qualified package extension methods and Unicode passed")

# Regressions for bound extensions, independent namespaces, Unicode selective
# imports, explicit superclass calls, reserved identifiers and callbacks.
files["mon_fichier.lmno"] += '''
function collision(; return:(int)):{return 10}
pkgExtension.defin("collision",(),return:(int)):{return 20}
pkgExtension.defin("one",(x:(int)),return:(int)):{return x+1}
'''
source=r'''
addm //mon_fichier, pkgExtension, multitasks//
#[mon_fichier, pkgExtension, multitasks]#.init()
pkgExtension.defin("du unicode! 中文 é",(),return:(int)):{return 123}
dynamique ext=mon_fichier.pkgExtension
assert(ext.method("du unicode! 中文 é",())==42)
dynamique callable=ext.method
assert(callable("du unicode! 中文 é",())==42)
assert(mon_fichier.collision()==10)
assert(ext.method("collision",())==20)
assert(ext.method("one",(41,))==42)
from //mon_fichier// load {"du unicode! 中文 é" as greeting, collision as direct}
assert(greeting()==42 AND direct()==10)
function same(; return:(int)):{return 10}
pkgExtension.defin("same",(),return:(int)):{return 20}
assert(same()==10 AND pkgExtension.method("same",())==20)
class Base:{
    var x:(int)=0
    function init(value:(int); return:(VOID)):{self.x=value}
    function value(; return:(int)):{return self.x}
}
class Child extends Base:{
    function init(value:(int); return:(VOID)):{super.init(value+1)}
    function value(; return:(int)):{return super.value()+2}
}
class Grandchild extends Child:{
    function init(value:(int); return:(VOID)):{super.init(value+3)}
    function value(; return:(int)):{return super.value()+4}
}
dynamique c=Grandchild(10)
assert(c.x==14 AND c.value()==20)
function worker(n:(int); return:(int)):{return n+pkgExtension.method("same",())}
var task:(int)=multitasks.thread(worker,(22,))
multitasks.start(task)
multitasks.join(task)
assert(multitasks.result(task)==42)
var errors:(int)=0
try:{ext.method("_secret",())}except():{errors++}
try:{callable("_secret",())}except():{errors++}
try:{ext.method("one",(41))}except():{errors++}
assert(errors==3)
'''
for mode in ("1","0"):
    r=run(source,files=files,mode=mode);assert r.returncode==0,r.stderr
for source in ('function return(; return:(int)):{return 1}', 'class super:{}','dynamique self=1','function f(if:(int); return:(int)):{return 1}'):
    r=run(source);assert r.returncode!=0 and "reserved identifier" in r.stderr,r.stderr
print("Bound namespaces, reference aliases, super, selective imports, reserved words and multitasks callbacks passed")

# A lazy from-use of an extension alias must also produce a public bound view.
files["lazy_pkg.lmno"]='''addm //pkgExtension// as //pe//
pe.init()
pe.defin("public hello",(),return:(int)):{return 55}
pe.defin("_private",(),return:(int)):{return 3}
'''
# Lazy method references only initialize the requested binding; definitions
# resolve from their owning scope even when no ordinary package function ran.
source='''addm //lazy_pkg//
dynamique ext=from #lazy_pkg# use {pe}
assert(ext.method("public hello",())==55)
var rejected:(bool)=FALSE
try:{ext.method("_private",())}except():{rejected=TRUE}
assert(rejected)
'''
for mode in ("1","0"):
    r=run(source,files=files,mode=mode);assert r.returncode==0,r.stderr
for source in ('addm //math// as //return//','from //mon_fichier// load {collision as while}'):
    r=run(source,files=files);assert r.returncode!=0 and "reserved identifier" in r.stderr,r.stderr
