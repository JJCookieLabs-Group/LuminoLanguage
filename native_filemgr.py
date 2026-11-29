"""Native filemgr functions for Lumino. Only standard-library dependencies."""
from pathlib import Path
import shutil


def append(path, text):
    with Path(path).open('a', encoding='utf-8', newline='') as file:
        return file.write(text)


def binary_data(data):
    if isinstance(data, bytes):
        return data
    if not isinstance(data, (list, tuple)) or not all(type(v) is int and 0 <= v <= 255 for v in data):
        raise TypeError('binary data must be bytes or a sequence of integers in 0..255')
    return bytes(data)


def appendbytes(path, data):
    content = binary_data(data)
    with Path(path).open('ab') as file:
        return file.write(content)


def create(path):
    Path(path).touch(exist_ok=False)


def readlines(path):
    with Path(path).open('r', encoding='utf-8') as file:
        return file.read().splitlines()


def writelines(path, lines):
    if not isinstance(lines, (list, tuple)) or not all(isinstance(line, str) for line in lines):
        raise TypeError('writelines requires a list or tuple of strings')
    return Path(path).write_text(''.join(line + '\n' for line in lines), encoding='utf-8', newline='')


def new_destination(path):
    dest = Path(path)
    if dest.exists() or dest.is_symlink():
        raise FileExistsError(str(dest))
    return dest


def copy(src, dst):
    return str(shutil.copy2(src, new_destination(dst)))


def move(src, dst):
    return str(shutil.move(src, new_destination(dst)))


def rename(src, dst):
    return str(Path(src).rename(new_destination(dst)))


def copytree(src, dst):
    return str(shutil.copytree(src, new_destination(dst), symlinks=True))


def glob(path, pattern):
    return sorted(str(p) for p in Path(path).glob(pattern))


FUNCTIONS = {
    'exists': lambda path: Path(path).exists(),
    'read': lambda path: Path(path).read_text(encoding='utf-8'),
    'write': lambda path, text: Path(path).write_text(text, encoding='utf-8', newline=''),
    'create': create,
    'delete': lambda path: Path(path).unlink(),
    'copy': copy,
    'move': move,
    'rename': rename,
    'append': append,
    'mkdir': lambda path: Path(path).mkdir(parents=True, exist_ok=True),
    'rmdir': lambda path: Path(path).rmdir(),
    'listdir': lambda path: sorted(p.name for p in Path(path).iterdir()),
    'size': lambda path: Path(path).stat().st_size,
    'isfile': lambda path: Path(path).is_file(),
    'isdir': lambda path: Path(path).is_dir(),
    'islink': lambda path: Path(path).is_symlink(),
    'readbytes': lambda path: Path(path).read_bytes(),
    'writebytes': lambda path, data: Path(path).write_bytes(binary_data(data)),
    'appendbytes': appendbytes,
    'readlines': readlines,
    'writelines': writelines,
    'basename': lambda path: Path(path).name,
    'dirname': lambda path: str(Path(path).parent),
    'extension': lambda path: Path(path).suffix,
    'stem': lambda path: Path(path).stem,
    'join': lambda *parts: str(Path(*parts)),
    'absolute': lambda path: str(Path(path).absolute()),
    'resolve': lambda path: str(Path(path).resolve()),
    'cwd': lambda: str(Path.cwd()),
    'modified': lambda path: Path(path).stat().st_mtime,
    'accessed': lambda path: Path(path).stat().st_atime,
    'glob': glob,
    'copytree': copytree,
    'isabsolute': lambda path: Path(path).is_absolute(),
}
