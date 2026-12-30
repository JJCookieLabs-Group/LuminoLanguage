"""Diagnostic snapshot of real resident pages of a child, not a benchmark.
Separate paused diagnostic cases identify the fixed cost; original peak
benchmark remains unchanged. Never trim memory or change the tested process.
"""
import collections, ctypes as C, os, pathlib, re, subprocess, sys, tempfile
from ctypes import wintypes as W
def windows_pages(pid):
    k=C.WinDLL('kernel32',use_last_error=True);p=C.WinDLL('psapi',use_last_error=True)
    k.OpenProcess.argtypes=[W.DWORD,W.BOOL,W.DWORD];k.OpenProcess.restype=W.HANDLE
    k.CloseHandle.argtypes=[W.HANDLE]
    class MBI(C.Structure):
        _fields_=[('base',C.c_void_p),('allocationBase',C.c_void_p),('allocationProtect',W.DWORD),
                  ('regionSize',C.c_size_t),('state',W.DWORD),('protect',W.DWORD),('type',W.DWORD)]
    k.VirtualQueryEx.argtypes=[W.HANDLE,C.c_void_p,C.POINTER(MBI),C.c_size_t];k.VirtualQueryEx.restype=C.c_size_t
    p.QueryWorkingSet.argtypes=[W.HANDLE,C.c_void_p,W.DWORD];p.QueryWorkingSet.restype=W.BOOL
    p.GetMappedFileNameW.argtypes=[W.HANDLE,C.c_void_p,W.LPWSTR,W.DWORD];p.GetMappedFileNameW.restype=W.DWORD
    h=k.OpenProcess(0x410,False,pid)
    if not h: raise OSError(C.get_last_error(),'OpenProcess')
    totals=collections.Counter();names={}
    try:
        # Windows x64 base pages are 4096 bytes; PSAPI_WORKING_SET_BLOCK
        # stores VirtualPage in the high bits and attributes in low 12 bits.
        buf=(C.c_size_t*131073)()
        if not p.QueryWorkingSet(h,buf,C.sizeof(buf)):raise OSError(C.get_last_error(),'QueryWorkingSet')
        n=buf[0]
        if n>=len(buf):raise ValueError(n)
        for word in buf[1:n+1]:
            addr=word&~4095;m=MBI()
            if not k.VirtualQueryEx(h,addr,C.byref(m),C.sizeof(m)):
                totals['unclassified']+=4096;continue
            if m.type in (0x1000000,0x40000):
                key=m.allocationBase
                if key not in names:
                    path=C.create_unicode_buffer(1024)
                    ok=p.GetMappedFileNameW(h,addr,path,len(path))
                    names[key]=('image:' if m.type==0x1000000 else 'mapped:')+(path.value.split('\\')[-1] if ok else '<unknown>')
                label=names[key]
            else:label='private' if m.type==0x20000 else 'other'
            totals[label]+=4096
    finally:k.CloseHandle(h)
    return totals
def linux_pages(pid):
    totals=collections.Counter();label='unknown'
    for line in pathlib.Path(f'/proc/{pid}/smaps').read_text().splitlines():
        if re.match(r'^[0-9a-f]+-[0-9a-f]+ ',line):
            cols=line.split(maxsplit=5);label=pathlib.Path(cols[5]).name if len(cols)>5 else 'anonymous'
        elif line.startswith('Rss:'):totals[label]+=int(line.split()[1])*1024
    return totals
def run(exe,src,data,case):
    with open(os.devnull,'wb') as err:
        p=subprocess.Popen([str(exe),str(src)],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err,
            env=dict(os.environ,LUMINO_VM='1',LUMINO_LVM_LOCAL='1',LUMINO_LEGACY='0'))
        try:
            p.stdin.write(data);p.stdin.flush()
            # Marker is emitted before sleeping. If stdout is buffered, use
            # one explicit flush via Console.println on the terminal-independent pipe.
            import time
            time.sleep(.6)
            if p.poll() is not None:raise RuntimeError(('diagnostic exited',p.returncode))
            pages=(windows_pages if os.name=='nt' else linux_pages)(p.pid)
            print('PROFILE',exe.name,case,'total MiB',round(sum(pages.values())/1048576,3),flush=True)
            for name,size in pages.most_common():print('PAGE',case,name,round(size/1048576,3),flush=True)
            out=p.communicate(timeout=10)[0]
            assert p.returncode==0 and b'RAM_READY' in out,(p.returncode,out)
        finally:
            if p.poll() is None:p.kill();p.wait()
with tempfile.TemporaryDirectory() as d:
    d=pathlib.Path(d)
    tiny=d/'tiny.lmno';tiny.write_text('addm //Console, time//\n#[Console, time]#.init()\nConsole.println("RAM_READY")\ntime.sleep(3)\n')
    benchmark=d/'diagnostic.lmno';benchmark.write_text((pathlib.Path(__file__).parent/'benchmark12'/'benchmark.lmno').read_text()+'\nConsole.println("RAM_READY")\ntime.sleep(3)\n')
    for exe in map(lambda x:pathlib.Path(x).resolve(),sys.argv[1:]):
        run(exe,tiny,b'','tiny')
        run(exe,benchmark,b'12345\n1\n','benchmark')
