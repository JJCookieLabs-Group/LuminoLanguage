import os,pathlib,subprocess,sys,tempfile
exe=pathlib.Path(sys.argv[1]).resolve()
env=dict(os.environ,LUMINO_LEGACY="0")
def run(src,stdin=""):
    with tempfile.TemporaryDirectory() as d:
        path=pathlib.Path(d)/"test.lmno";path.write_text(src,encoding="utf-8")
        return subprocess.run([str(exe),str(path)],input=stdin,encoding="utf-8",stdout=subprocess.PIPE,stderr=subprocess.PIPE,env=env,timeout=10)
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
