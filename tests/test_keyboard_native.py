"""Verify LPM install, redirected input and real POSIX terminal events."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import json
import time

engine, lpm, plugin, output = (Path(s).resolve() for s in sys.argv[1:5])
output.mkdir(parents=True, exist_ok=True)
with tempfile.TemporaryDirectory() as td:
    root = Path(td)
    env = dict(os.environ, LUMINO_HOME=str(root / "home"), LUMINO_LEGACY="0")
    package_dir = root / "package"
    package_dir.mkdir()
    shutil.copy2(plugin, package_dir / plugin.name)
    (package_dir / "package.json").write_text(json.dumps({
        "format": "lmpkg-2", "name": "keyboard", "version": "1.1.0", "runtime_range": ">=2.6.2 <2.6.3", "dependencies": {}
    }), encoding="utf-8")
    def run(argv, cwd=root, **kw):
        return subprocess.run([str(x) for x in argv], cwd=cwd, env=env, timeout=30,
                              capture_output=True, text=True, encoding="utf-8", **kw)
    result = run([lpm, "build"], cwd=package_dir)
    assert result.returncode == 0, (result.stdout, result.stderr)
    pkg = next(package_dir.glob("*.lmpkg"))
    result = run([lpm, "install", pkg])
    assert result.returncode == 0, (result.stdout, result.stderr)
    result = run([lpm, "verify", "keyboard"])
    assert result.returncode == 0 and "OK" in result.stdout, (result.stdout, result.stderr)
    def script(name, source):
        p = root / name
        p.write_text("addm //keyboard, Console//\n#[keyboard, Console]#.init()\n" + source, encoding="utf-8")
        return p
    fail = script("redirected.lmno", "assert(NOT keyboard.available())\nkeyboard.read(0)\n")
    result = run([engine, fail], stdin=subprocess.DEVNULL)
    assert result.returncode != 0 and "interactive" in result.stderr, result.stderr
    for invalid in ("keyboard.start(1)", "keyboard.stop(1)", "keyboard.read(-2)", "keyboard.read(2147483648)", "keyboard.read(\"a\")", "keyboard.poll(0)"):
        result = run([engine, script("invalid.lmno", invalid)], stdin=subprocess.DEVNULL)
        assert result.returncode != 0 and "interactive" not in result.stderr, (invalid, result.stderr)
    print("KEYBOARD_INSTALL_AND_ARGUMENTS_OK")
    redirected = run([engine, script("redirected_session.lmno", "keyboard.start()")], stdin=subprocess.DEVNULL)
    assert redirected.returncode != 0 and "interactive" in redirected.stderr
    fast = script("fast.lmno", '''
addm //time//
time.init()
var a:(float)=time.start()
for (var i:(int)=0,i<20000,i++):{assert(keyboard.poll()=="")}
var ordinary:(float)=time.end(a)
keyboard.start()
a=time.start()
for (var i:(int)=0,i<20000,i++):{assert(keyboard.poll()=="")}
var session:(float)=time.end(a)
keyboard.stop()
Console.println("KEYBOARD_POLL_BENCH seconds/20000 ",ordinary," ",session)
''')
    if os.name == "posix":
        import pty
        import termios
        def interactive(source, payload):
            master, slave = pty.openpty()
            old = termios.tcgetattr(slave)
            try:
                proc = subprocess.Popen([str(engine), str(source)], stdin=slave, stdout=subprocess.PIPE,
                                        stderr=subprocess.PIPE, cwd=root, env=env)
                try:
                    if payload is not None:
                        deadline = time.monotonic() + 5
                        while termios.tcgetattr(slave)[3] & termios.ICANON:
                            if proc.poll() is not None or time.monotonic() > deadline:
                                raise AssertionError("raw read did not start")
                            time.sleep(0.005)
                        os.write(master, payload)
                    out, err = proc.communicate(timeout=10)
                    assert proc.returncode == 0, (out, err)
                    actual = termios.tcgetattr(slave)
                    assert actual == old, ("terminal attributes not restored", old, actual)
                    return out.decode("utf-8")
                finally:
                    if proc.poll() is None:
                        proc.kill()
                        proc.communicate()
            finally:
                os.close(master)
                os.close(slave)
        source = script("keys.lmno", '''
assert(keyboard.available())
assert(keyboard.read(3000)=="a")
assert(keyboard.read(3000)=="UP")
assert(keyboard.read(3000)=="F1")
assert(keyboard.read(3000)=="ENTER")
assert(keyboard.read(3000)=="é")
assert(keyboard.read(3000)=="😀")
assert(keyboard.read(3000)=="CTRL+C")
assert(keyboard.read(3000)=="ESC")
Console.println("KEYBOARD_KEYS_OK")
''')
        assert "KEYBOARD_KEYS_OK" in interactive(source, b"a\x1b[A\x1bOP\r"+ "é😀".encode()+b"\x03\x1b")
        timeout = script("timeout.lmno", '''
assert(keyboard.available())
assert(keyboard.poll()=="")
assert(keyboard.read(30)=="")
Console.println("KEYBOARD_TIMEOUT_OK")
''')
        assert "KEYBOARD_TIMEOUT_OK" in interactive(timeout, None)
        burst = script("burst.lmno", '''
keyboard.start()
assert(keyboard.read(3000)=="a")
assert(keyboard.poll()=="UP")
assert(keyboard.poll()=="é")
assert(keyboard.poll()=="")
assert(keyboard.read(200)=="ESC")
keyboard.stop()
Console.println("KEYBOARD_BURST_OK")
''')
        assert "KEYBOARD_BURST_OK" in interactive(burst, b"a\x1b[A"+ "é".encode()+b"\x1b")
        print(interactive(fast, None),flush=True)
        print("KEYBOARD_PTY_OK: ASCII, Unicode, arrows, F1, Enter, Ctrl+C, Esc, poll, timeout, mode restoration")
    else:
        # A private console exclusively for this test process and its child.
        import ctypes as C
        from ctypes import wintypes as W
        k = C.WinDLL("kernel32", use_last_error=True)
        k.FreeConsole()
        if not k.AllocConsole():
            raise C.WinError(C.get_last_error())
        class Key(C.Structure):
            _fields_ = [("down", W.BOOL), ("repeat", W.WORD), ("vk", W.WORD),
                        ("scan", W.WORD), ("char", W.WCHAR), ("state", W.DWORD)]
        class Data(C.Union):
            _fields_ = [("key", Key),("padding", C.c_byte * 16)]
        class Event(C.Structure):
            _fields_ = [("kind", W.WORD),("data", Data)]
        k.WriteConsoleInputW.argtypes = [W.HANDLE, C.POINTER(Event), W.DWORD, C.POINTER(W.DWORD)]
        k.GetConsoleMode.argtypes = [W.HANDLE, C.POINTER(W.DWORD)]
        k.GetConsoleMode.restype = W.BOOL
        import msvcrt
        try:
            with open("CONIN$", "rb", buffering=0) as console:
                h = msvcrt.get_osfhandle(console.fileno())
                old = W.DWORD()
                assert k.GetConsoleMode(h,C.byref(old))
                burst = script("win_burst.lmno", '''
keyboard.start()
assert(keyboard.read(3000)=="a")
assert(keyboard.poll()=="UP")
assert(keyboard.poll()=="b")
assert(keyboard.poll()=="b")
keyboard.stop()
Console.println("KEYBOARD_WIN_BURST_OK")
''')
                proc = subprocess.Popen([str(engine),str(burst)],stdin=console,stdout=subprocess.PIPE,stderr=subprocess.PIPE,cwd=root,env=env)
                try:
                    deadline = time.monotonic()+5
                    mode = W.DWORD()
                    while True:
                        assert k.GetConsoleMode(h,C.byref(mode))
                        if not mode.value & 2: break
                        assert proc.poll() is None and time.monotonic()<deadline, "console raw session not started"
                        time.sleep(.005)
                    records = (Event*5)()
                    for i,(down,vk,ch,repeat) in enumerate([(True,65,"a",1),(False,65,"a",1),(True,38,"\0",1),(False,38,"\0",1),(True,66,"b",2)]):
                        records[i].kind=1
                        records[i].data.key=Key(down,repeat,vk,0,ch,0)
                    count=W.DWORD()
                    assert k.WriteConsoleInputW(h,records,len(records),C.byref(count)) and count.value==len(records)
                    out,err=proc.communicate(timeout=10)
                    assert proc.returncode==0 and b"KEYBOARD_WIN_BURST_OK" in out,(out,err)
                    assert k.GetConsoleMode(h,C.byref(mode)) and old.value==mode.value,"console mode not restored"
                finally:
                    if proc.poll() is None: proc.kill();proc.communicate()
                k.FlushConsoleInputBuffer.argtypes=[W.HANDLE]
                assert k.FlushConsoleInputBuffer(h)
                proc=subprocess.run([str(engine),str(fast)],stdin=console,stdout=subprocess.PIPE,stderr=subprocess.PIPE,cwd=root,env=env,timeout=20)
                assert proc.returncode==0,(proc.stdout,proc.stderr)
                print(proc.stdout.decode("utf-8"),flush=True)
                print("KEYBOARD_WINDOWS_CONSOLE_OK")
        finally:
            k.FreeConsole()
    shutil.copy2(pkg, output / pkg.name)
