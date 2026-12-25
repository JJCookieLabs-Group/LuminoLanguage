"""Verify the Windows default icon resources are the exact supplied ICO images."""
import collections
from pathlib import Path
import struct
import sys

exe, ico = (Path(arg).read_bytes() for arg in sys.argv[1:])

def u16(data, at):
    return struct.unpack_from('<H', data, at)[0]

def u32(data, at):
    return struct.unpack_from('<I', data, at)[0]

assert exe[:2] == b'MZ' and ico[:4] == b'\x00\x00\x01\x00'
pe = u32(exe, 0x3c)
assert exe[pe:pe+4] == b'PE\x00\x00'
count = u16(exe, pe+6)
optional = pe+24
magic = u16(exe, optional)
assert magic in (0x10b, 0x20b)
directories = optional+(112 if magic==0x20b else 96)
resource_rva = u32(exe, directories+16)
assert resource_rva
sections = optional+u16(exe, pe+20)

def offset(rva):
    for i in range(count):
        section = sections+40*i
        size, start, raw_size, raw_at = struct.unpack_from('<IIII', exe, section+8)
        if start <= rva < start+max(size, raw_size):
            assert rva-start < raw_size
            return raw_at+rva-start
    raise AssertionError(f'Unmapped RVA {rva}')

root = offset(resource_rva)

def entries(directory):
    start = root+directory
    size = u16(exe, start+12)+u16(exe, start+14)
    return [struct.unpack_from('<II', exe, start+16+8*i) for i in range(size)]

def sub(directory, ident):
    matches = [target for name, target in entries(directory) if name==ident]
    assert len(matches)==1 and matches[0]&0x80000000, (directory, ident, matches)
    return matches[0]&0x7fffffff

def data(directory, ident):
    language = sub(directory, ident)
    leaves = entries(language)
    assert leaves
    result = []
    for _, leaf in leaves:
        assert not leaf&0x80000000
        rva, size = struct.unpack_from('<II', exe, root+leaf)
        pos=offset(rva)
        result.append(exe[pos:pos+size])
    return result

icons = sub(0, 3)  # RT_ICON
icon_groups = sub(0, 14)  # RT_GROUP_ICON
# The resource script declares group 1 as the default application icon.
groups = data(icon_groups, 1)
expected=collections.Counter()
for i in range(u16(ico,4)):
    record=6+i*16
    size, pos = struct.unpack_from('<II',ico,record+8)
    expected[ico[pos:pos+size]]+=1
assert expected
for group in groups:
    assert group[:4]==b'\x00\x00\x01\x00'
    actual=collections.Counter()
    for i in range(u16(group,4)):
        record=6+i*14
        size, ident = struct.unpack_from('<IH', group, record+8)
        matching = data(icons, ident)
        assert matching and all(len(payload)==size for payload in matching)
        actual[matching[0]]+=1
    assert actual==expected, 'Embedded icon resources differ from the supplied ICO'
print(f'WINDOWS_ICON_OK {sum(expected.values())} exact embedded icon images')
