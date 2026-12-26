# smanip — integrated string manipulation

```lmno
addm //lumlan//
addm //smanip//
lumlan.init()
smanip.init()
var s:(string)="  Hello Lumino  "
lumlan.cprint(s.smanip.trim().smanip.upper())
var d:(dct)='{"a":1}'.smanip.dict()
```

`smanip` is built into lumino.exe; no LPM package is needed. The namespace on strings requires the built-in module to be imported and initialized (including an initialized alias). All calls are positional. String operations return new values rather than changing the string. Chaining, string literals and string-valued expressions work. Existing direct string methods remain available for compatibility with packages such as json; new code should use `.smanip`. Generic operations like `.type()`, indexing, slicing, `+` and `in` remain independent.

| Method | Meaning |
|---|---|
| `upper()`, `lower()`, `capitalize()`, `swapcase()` | ASCII case operations; preserve other UTF-8 bytes |
| `trim()`, `strip()`, `lstrip()`, `rstrip()` | Remove spaces, tabs, CR and LF |
| `len()`, `reverse()` | Count/reverse UTF-8 code points (not grapheme clusters) |
| `contains(s)`, `find(s)`, `rfind(s)`, `count(s)` | Search; find returns byte offset or -1; count non-overlapping occurrences (empty needle: byte length + 1) |
| `startswith(s)`, `endswith(s)`, `removeprefix(s)`, `removesuffix(s)` | Prefix/suffix operations |
| `split([separator])` | Whitespace splitting by default, otherwise exact separator |
| `join(iterable)` | Join strings with the receiver as separator |
| `replace(old,new)` | Replace all non-overlapping matches; empty pattern rejected |
| `isdigit()`, `isalpha()`, `isalnum()`, `isspace()`, `islower()`, `isupper()` | ASCII character classification |
| `int()`, `float()`, `bool()`, `byte()`, `char()` | Convert strings to scalar values |
| `dict()` / `dct()`, `list()` / `lst()`, `tuple()`, `set()`, `bytes()`, `complex()` | Parse data literals into collections or complex values |
| `value()` | Data-only parser, never evaluates code |
| `str()` / `string()` | Return the string |

See LANGUAGE.md for conversion semantics. Full Unicode case mapping, Unicode classification and grapheme segmentation are not implemented. Legacy `find()` offsets are preserved (bytes, not character indices).
