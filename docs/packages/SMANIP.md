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
| `encode(encoding)` | Encode text as Base64, Hex or character-encoding bytes (see below) |
| `value()` | Data-only parser, never evaluates code |
| `str()` / `string()` | Return the string |

See [LANGUAGE.md](../../LANGUAGE.md) for conversion semantics. Full Unicode case mapping, Unicode classification and grapheme segmentation are not implemented. Legacy `find()` offsets are preserved (bytes, not character indices).

## Encoding (2.4.52)

`s.smanip.encode(encoding)` encodes a string without changing it. The encoding name is case-insensitive; hyphens and underscores are ignored. The module must be imported and initialized.

| Encoding | Return type | Behavior |
|---|---|---|
| `base64`, `base64url` | `string` | RFC 4648, padded with `=`, no line breaks |
| `hex`, `base16` | `string` | Lowercase hexadecimal of UTF-8 storage bytes |
| `utf-8`, `utf-8-sig` | `bytes` | UTF-8, optional BOM for sig |
| `utf-16le`, `utf-16be`, `utf-16` | `bytes` | Explicit byte order without BOM; plain utf-16 is LE with BOM |
| `utf-32le`, `utf-32be`, `utf-32` | `bytes` | Explicit byte order without BOM; plain utf-32 is LE with BOM |
| `ascii`, `us-ascii` | `bytes` | Strict ASCII |
| `latin-1`, `iso-8859-1` | `bytes` | Strict ISO-8859-1 |

```lmno
addm //lumlan//
addm //smanip//
lumlan.init()
smanip.init()
var encoded:(string)="Hello World!".smanip.encode("base64")
var octets:(bytes)="é".smanip.encode("utf-8")
assert(encoded=="SGVsbG8gV29ybGQh")
assert(octets[0]==195)
assert(octets[1]==169)
```

Base64 and Hex transform the underlying bytes; the character encodings validate UTF-8 and reject unrepresentable characters with `UnicodeError` (including byte offset). An unknown name raises `ValueError`; a non-string name raises `TypeError`. Incorrect argument counts are rejected. This method is not encryption or hashing. Decoding is not part of this release.
