import pathlib, subprocess, sys, tempfile
exe = pathlib.Path(sys.argv[1]).resolve()
invalid = ["addm ////", "addm //math,//", "addm //math,,time//", "addm //math time//", "addm //math,math//", "addm //math,time// as //x//", "addm //math,time// as //random:x//", "addm //math,time// as //math:x,math:y//", "addm //math,time// as //math:time//", "addm //math,time// as //math:x,time:x//", "addm //math,time// as //math:x,//", "#[]#.init()", "#[math,]#.init()", "#[math,math]#.init()", "#[math,time]#.init(1)", "#[math,time]#.other()", "var x = #[math]#.init()", "from #[math,time]# use {pi}"]
with tempfile.TemporaryDirectory() as d:
    p = pathlib.Path(d) / "test.lmno"
    for code in invalid:
        p.write_text(code, encoding="utf-8")
        res = subprocess.run([str(exe), "check", str(p)], capture_output=True, timeout=10)
        assert res.returncode != 0, (code,res.stdout,res.stderr)
    p.write_text("addm //math//\n#[math, missing]#.init()\n", encoding="utf-8")
    res = subprocess.run([str(exe), str(p)], capture_output=True, timeout=10)
    assert res.returncode != 0, (res.stdout,res.stderr)
print(f"{len(invalid)} invalid syntax cases and 1 missing module rejected")
