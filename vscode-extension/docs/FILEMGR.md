# Native preview compatibility

The table below documents the shared Lumino 2.2 API. This native port implements all 34 names, with limitations: `move` uses same-filesystem rename, timestamps have seconds precision, glob supports `*`, `?`, `**` but not bracket classes, text decoding does not strictly validate UTF-8, and copy metadata behavior differs. See NATIVE.md. Use tuple argument syntax for selective calls.

# filemgr — Lumino 2.1

Register with `addm //filemgr//`. Call `from #filemgr# use {function("read",(path,))}` without initialization, or use `filemgr.init()` followed by `filemgr.read(path)` for full persistent loading. Paths are strings and relative paths are resolved from the current working directory. Text is UTF-8. Filesystem failures become Lumino errors and can be caught with `try` / `except`.

| Function | Return | Behavior |
|---|---|---|
| `exists(path)` | bool | Existing file or directory |
| `read(path)` | string | Read text (normalizes line endings) |
| `write(path,text)` | int | Create or overwrite; characters written |
| `create(path)` | VOID | Create empty file; fail if it exists |
| `delete(path)` | VOID | Delete file or symlink, not directories |
| `copy(src,dst)` | string | Copy file with metadata; destination must not exist |
| `move(src,dst)` | string | Move file or directory to a new path |
| `rename(src,dst)` | string | Rename to a new path on the same filesystem |
| `append(path,text)` | int | Append text; create if missing |
| `mkdir(path)` | VOID | Create directories including parents |
| `rmdir(path)` | VOID | Remove empty directory only |
| `listdir(path)` | lst | Sorted immediate child names |
| `size(path)` | int | Size in bytes for files |
| `isfile(path)` | bool | Regular file |
| `isdir(path)` | bool | Directory |
| `islink(path)` | bool | Symbolic link |
| `readbytes(path)` | bytes | Read binary contents |
| `writebytes(path,data)` | int | Overwrite binary file, return bytes written |
| `appendbytes(path,data)` | int | Append binary data, return bytes written |
| `readlines(path)` | lst | Text lines without line terminators |
| `writelines(path,lines)` | int | Overwrite with each string followed by LF |
| `basename(path)` | string | Final path component |
| `dirname(path)` | string | Parent path |
| `extension(path)` | string | Final suffix including dot, or empty string |
| `stem(path)` | string | Final component without final suffix |
| `join(part1,part2,...)` | string | Join path components |
| `absolute(path)` | string | Absolute path |
| `resolve(path)` | string | Absolute normalized path, resolving symlinks |
| `cwd()` | string | Current working directory |
| `modified(path)` | float | Last modification timestamp, Unix seconds |
| `accessed(path)` | float | Last access timestamp, Unix seconds |
| `glob(path,pattern)` | lst | Sorted matching paths; `**` allows recursive matching |
| `copytree(src,dst)` | string | Copy directory recursively, preserving symlinks; destination must not exist |
| `isabsolute(path)` | bool | Whether path is absolute |

`write`, `writebytes` and `writelines` overwrite existing data. Parent directories must already exist for writing and copying. `copy`, `move`, `rename` and `copytree` reject existing destination paths; this check is not atomic against concurrent filesystem changes. Symlink behavior follows Python pathlib/shutil and the operating system. Binary write operations accept bytes or a sequence of integers in 0..255. Directory deletion is deliberately non-recursive. Windows paths may use forward slashes or escaped backslashes. No extra Python dependencies are required for filemgr.
