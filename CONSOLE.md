# Console (2.6 alpha2)

Import `addm //Console//` and initialize `Console.init()`.

| Method | Behaviour |
|---|---|
| `print(values...)` | Writes values without a newline. |
| `println(values...)` | Writes values, then a newline. |
| `printf(format, values...)` | Formatted output: `%s`, `%c`, `%b`, `%d`, `%i`, `%x`, `%X`, `%f`, `%e`, `%g`, `%%`; supported widths and precisions. |
| `scan(variable)` | Reads a line into the declared variable with type conversion. |
| `question(prompt)` | Prints a prompt and returns the input line as a string. |
| `clear()` | Clears an interactive terminal. |
| `color(name)` or `color((r,g,b))` | Selects foreground color. |
| `colorReset()` | Restores default color. |
| `delete(n)` | Erases up to n preceding columns of current output line on a supported terminal. |
| `lumino()` | Prints the ASCII logo in yellow and orange; restores previous color. |

ANSI effects are suppressed when output is redirected. Delete is a terminal display operation, not a string operation; width tracking is approximate for combining characters, wide Unicode glyphs and wrapped lines. Input is restricted to the main interpreter rather than multitasks workers. Individual output calls are synchronized, not a series of calls.
