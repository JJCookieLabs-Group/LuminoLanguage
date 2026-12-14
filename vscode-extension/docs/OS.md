# OS — Python-inspired standard module (2.3-dev3)

```lmno
addm //OS//
addm //lumlan//
lumlan.init()
lumlan.cprint(OS.getcwd(),"\n")
lumlan.cprint(OS.name,"\n")
var path:(string)=OS.path.join(OS.getcwd(),"data.txt")
lumlan.cprint(OS.path.exists(path),"\n")
```

Unlike other modules, OS is initialized automatically by `addm`; `OS.init()` is allowed but unnecessary. `OS.name` is `nt` on Windows and `posix` on Linux. `OS.platform()` returns the friendly system name. `OS.sep`, `OS.pathsep`, `OS.linesep` are strings.

- Directories and files: `getcwd()`, `chdir(path)`, `listdir([path])`, `mkdir(path)`, `makedirs(path[, exist_ok])`, `rmdir(path)`, `remove(path)`, `unlink(path)`, `rename(src,dst)`.
- Environment: `getenv(name[, default])`, `putenv(name,value)`, `unsetenv(name)`, `hasenv(name)`, `getenviron()`; `OS.environ` returns a fresh dictionary snapshot, not a writable proxy. Environment changes affect this process and its future children only.
- Paths: `OS.path.join(...)`, `exists`, `isfile`, `isdir`, `islink`, `basename`, `dirname`, `abspath`, `realpath`, `normpath`, `isabs`, `getsize`, `getmtime`, `getatime`, `split`, `splitext`, `expanduser` (current user only).
- System: `getpid()`, `cpu_count()`, `architecture()`, `iswindows()`, `islinux()`, `home()`, `tempdir()`, `diskspace(path)`, `luminohome()`, `system(command)`.
- Aliases: `cwd`, `pid`, `cpucount`, `separator`, `pathseparator`.

`system` runs a shell command with the current user's permissions; never concatenate untrusted input. Return status follows C system() (POSIX wait status on Linux). This is a subset, not an exact Python os implementation: no fork/exec, descriptors, signals, stat objects or writable environ proxy yet. Path and rename semantics follow C++ filesystem/filemgr and can differ from Python. No Python runtime is required.
