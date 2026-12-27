"""Development-only integration tests. The shipped executables do not require Python."""
import http.server
import hashlib
import shutil
import json
import os
import pathlib
import re
import socket
import subprocess
import sys
import tempfile
import threading
import urllib.error
import urllib.request

EXE = str(pathlib.Path(sys.argv[1]).resolve())
ROOT = pathlib.Path(__file__).resolve().parents[1]
ENV = os.environ | {"LUMINO_NO_BROWSER": "1", "NO_PROXY": "localhost,127.0.0.1", "no_proxy": "localhost,127.0.0.1"}
OPENER = urllib.request.build_opener(urllib.request.ProxyHandler({}))

def run(file, cwd):
    p = subprocess.run([EXE, str(file)], cwd=cwd, env=ENV, capture_output=True, text=True, timeout=20)
    assert p.returncode == 0, (p.stdout, p.stderr)
    return p.stdout

def fetch_http(url, method="GET", headers=None, status=200):
    try:
        with OPENER.open(urllib.request.Request(url, method=method, headers=headers or {}), timeout=5) as r:
            assert r.status == status
            return r.read()
    except urllib.error.HTTPError as e:
        assert e.code == status, (url, e.code, status)
        return e.read()

class Mock(http.server.BaseHTTPRequestHandler):
    def log_message(self, *_): pass
    def reply(self):
        data = self.rfile.read(int(self.headers.get("Content-Length", 0)))
        payload = json.dumps({"method": self.command, "path": self.path, "body": json.loads(data) if data else None, "header": self.headers.get("X-Test"), "cookie": self.headers.get("Cookie"), "number": 2**100, "unicode": "你好 🌟"}, ensure_ascii=True).encode()
        status = 404 if self.path.startswith("/missing") else (201 if self.command == "POST" else 200)
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(payload)))
        self.send_header("X-Test-Response", "yes")
        self.end_headers()
        if self.command != "HEAD": self.wfile.write(payload)
    do_GET = do_POST = do_PUT = do_PATCH = do_DELETE = do_OPTIONS = do_HEAD = reply

with tempfile.TemporaryDirectory() as td:
    d=pathlib.Path(td)
    if len(sys.argv)>3:
        lpm=str(pathlib.Path(sys.argv[2]).resolve()); plugin=pathlib.Path(sys.argv[3]).resolve()
        ENV["LUMINO_HOME"]=str(d/"home")
        ENV["LPM_REGISTRY"]=str(d/"registry")
        build=d/"package"; build.mkdir(); shutil.copy2(plugin,build/plugin.name)
        (build/"package.json").write_text(json.dumps({"format":"lmpkg-2","name":"lumWebsite","version":"1.0.0","dependencies":{}}))
        def lpmrun(*args, ok=True):
            p=subprocess.run([lpm,*args],cwd=build,env=ENV,capture_output=True,text=True,timeout=30)
            assert (p.returncode==0)==ok,(args,p.stdout,p.stderr)
            return p.stdout+p.stderr
        missing=d/"missing.lmno";missing.write_text("addm //lumWebsite//\n")
        p=subprocess.run([EXE,str(missing)],env=ENV,capture_output=True,text=True)
        assert p.returncode!=0 and "module not found" in p.stderr,p.stderr
        lpmrun("build")
        pkg=next(build.glob("*.lmpkg")); obj=json.loads(pkg.read_text()); platform=obj["platform"]
        registry=d/"registry"; target=registry/"packages"/"lumWebsite";target.mkdir(parents=True)
        shutil.copy2(pkg,target/("1.0.0-"+platform+".lmpkg"))
        (registry/"registry.json").write_text(json.dumps({"format":"lpr-1","packages":{"lumWebsite":{"latest":"1.0.0","versions":{"1.0.0":{"platforms":{platform:{"sha256":hashlib.sha256(pkg.read_bytes()).hexdigest()}}}}}}}))
        assert "Installed lumWebsite" in lpmrun("install","lumWebsite")
        assert "lumWebsite 1.0.0 OK" in lpmrun("verify")
        installed=d/"home"/"packages"/"ext"/"lumWebsite"/plugin.name
        original=installed.read_bytes(); installed.write_bytes(original+b"tamper")
        missing.write_text("addm //lumWebsite//\nlumWebsite.init()\n")
        p=subprocess.run([EXE,str(missing)],env=ENV,capture_output=True,text=True)
        assert p.returncode!=0 and "integrity mismatch" in p.stderr,p.stderr
        installed.write_bytes(original)
        # Ensure native packages work in the 2.6 syntax without migration mode.
        strict=d/"strict.lmno"
        strict.write_text('addm //lumWebsite// as //lw//\nlw.init()\nlw.title("Strict 2.6.2")\nlw.text("Native package OK")\nlw.export("strict.html")\n',encoding="utf-8")
        p=subprocess.run([EXE,str(strict)],cwd=d,env=ENV | {"LUMINO_LEGACY":"0"},capture_output=True,text=True,timeout=20)
        assert p.returncode==0,(p.stdout,p.stderr)
        assert "Native package OK" in (d/"strict.html").read_text(encoding="utf-8")
        print("PASS: strict 2.6 native package")
    # Render / export / legacy named syntax and HTML escaping.
    source=d/"static_test.lmno"
    source.write_text('''addm //lumlan//
addm //lumWebsite// as //lw//
lumlan.init()
lw.init()
lw.title("Test <title>")
lw.meta("description=test")
lw.navbar(pos:(tuple)=()):{lw.link("/","Home",underline:(bool)=FALSE)}
lw.row():{lw.text("<script>",size:24)}
var item:(any)=lw.text(content:(string)="old",id="x",style:(dct)={"bold":TRUE})
item.content="new"
assert(lw.get("x").content=="new")
lw.img("/static/p.png",alt="Example")
lw.vd("/static/v.mp4")
lw.markdown("## Hi\\n- item\\n**bold**")
lw.export("index.html")
''',encoding="utf-8")
    run(source,d)
    html=(d/"index.html").read_text(encoding="utf-8")
    for value in ["Test &lt;title&gt;","<nav", "text-decoration:none", "&lt;script&gt;", "font-weight:bold", "new</p>", "<img", "<video", "<h2>Hi</h2>","<li>item</li>"]:
        assert value in html,value
    print("PASS: rendering and component properties")
    # HTTP server and real callback execution.
    with socket.socket() as sock:
        sock.bind(("127.0.0.1",0)); port=sock.getsockname()[1]
    source=d/"server.lmno"
    server_source=(ROOT/"examples/httpserver.lmno").read_text().replace('"8080"',str(port))
    server_source=server_source.replace('lw.markdown(', 'function directClicked(; return:(VOID)):{count++ label.content="Count: \\f{count}"}\nlw.button(onclick=directClicked,content="Direct +1")\nlw.markdown(')
    source.write_text(server_source,encoding="utf-8")
    (d/"static").mkdir(); (d/"static/test.txt").write_text("hello"); (d/"static/private.LMNO").write_text("secret")
    proc=subprocess.Popen([EXE,str(source)],cwd=d,env=ENV,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
    try:
        line=proc.stdout.readline()
        assert "Lumino website:" in line, line
        base=f"http://127.0.0.1:{port}"
        html=fetch_http(base).decode(); key=re.search('data-lw-click="([^"]+)"',html)[1]
        keys=re.findall('data-lw-click="([^"]+)"',html);assert len(keys)==2,keys
        token=re.search("lwToken='([^']+)'",fetch_http(base+"/script.js").decode())[1]
        assert "Count: 0" in html
        for n in (1,2): assert f"Count: {n}" in fetch_http(base+"/__lw/event/"+key,"POST",{"X-Lumino-Token":token}).decode()
        assert "Count: 3" in fetch_http(base+"/__lw/event/"+keys[1],"POST",{"X-Lumino-Token":token}).decode()
        fetch_http(base+"/__lw/event/"+key,"POST",status=403)
        fetch_http(base,"GET",{"Host":"evil.example"},403)
        assert fetch_http(base+"/static/test.txt")==b"hello"
        for path in ("/missing","/static/../server.lmno","/static/private.LMNO","/server.lmno"): fetch_http(base+path,status=404)
        fetch_http(base,"PUT",status=405)
        assert fetch_http(base,"HEAD")==b""
        duplicate=subprocess.run([EXE,str(source)],env=ENV,capture_output=True,timeout=5)
        assert duplicate.returncode!=0
        print("PASS: HTTP GET/HEAD, events, token, static files, port conflict, blocked traversal")
    finally:
        proc.terminate();proc.communicate(timeout=5)
    server=http.server.ThreadingHTTPServer(("127.0.0.1",0),Mock)
    thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
    try:
        base=f"http://127.0.0.1:{server.server_port}"
        source=d/"api.lmno"
        source.write_text('''addm //lumlan//
addm //lumWebsite// as //lw//
lumlan.init()
lw.init()
var msg:(any)=lw.setNewAPI("BASE/test?q=1")
assert(msg.api.GetURL()=="BASE/test?q=1")
msg.api.SetTimeout(5)
assert(msg.api.GetTimeout()==5)
msg.api.SetHeader("X-Test","yes")
msg.api.SetCookie("session","demo")
assert(msg.api.GetCookies()["session"]=="demo")
var r:(any)=msg.api.GetContent()
assert(r["method"]=="GET")
assert(r["path"]=="/test?q=1")
assert(r["number"]==2**100)
assert(r["unicode"]=="你好 🌟")
assert(r["header"]=="yes")
assert(r["cookie"]=="session=demo")
assert(msg.api.GetStatus()==200)
assert(msg.api.IsSuccess())
assert(msg.api.GetHeader("X-Test-Response")=="yes")
assert(msg.api.GetHeaders()["content-type"]=="application/json")
assert(msg.api.GetResponseTime()>=0)
assert(msg.api.GetRawContent()!=bytes([]))
var post:(any)=msg.api.WriteContent({"n":3,"ok":TRUE,"arr":[1,2]})
assert(msg.api.GetStatus()==201)
assert(post["body"]["ok"]==TRUE)
assert(post["body"]["arr"][1]==2)
assert(msg.api.SetContent({"x":4})["method"]=="PUT")
assert(msg.api.UpdateContent({"x":5})["method"]=="PATCH")
assert(msg.api.RemoveContent()["method"]=="DELETE")
assert(msg.api.GetOptions()["method"]=="OPTIONS")
assert(msg.api.GetHead()["x-test-response"]=="yes")
msg.api.RemoveHeader("X-Test")
msg.api.RemoveCookie("session")
msg.api.SetHeader("X-Test","yes")
msg.api.SetCookie("session","demo")
msg.api.ClearHeaders()
msg.api.ClearCookies()
assert(msg.api.GetCookies()=={})
msg.api.SetURL("BASE/missing")
var missing:(any)=msg.api.GetContent()
assert(msg.api.GetStatus()==404)
assert(!msg.api.IsSuccess())
msg.api.Close()
lumlan.cprint("API OK")
'''.replace('BASE',base).replace('try():{pass} except():{pass}\n',''),encoding="utf-8")
        print(run(source,d))
        print("PASS: 25 API methods, JSON and status handling")
    finally:
        server.shutdown();server.server_close();thread.join()
print("All native website tests passed.")
