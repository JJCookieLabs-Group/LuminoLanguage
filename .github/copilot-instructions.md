# Lumino 2.1 development instructions

Lumino is an experimental independent language. Do not invent syntax or assume Python syntax is valid in .lmno files.

- Read LANGUAGE.md, README.md, ../docs/packages/FILEMGR.md and relevant examples before proposing code. Consult the interpreter and tests when documentation is ambiguous.
- Use .lmno files, addm //module//, and lumlan.init() before core operations.
- Declare variables with var name:(type)=value; use lst, TRUE, FALSE and VOID.
- Blocks use :{ ... }; conditions use if (condition), else (if (condition)), else().
- Named functions use function("name",[arguments]); see LANGUAGE.md for declarations.
- Use lumlan.cprint and lumlan.cscan; interpolation uses \f{expression}.
- Use /% for floor division and uppercase logical/bitwise operators.
- Use break:<"while"> or break:<"for"> for targeted loop control.
- Selective module calls use from #module# use {function("name",[arguments])}; direct module calls require initialization.
- Do not use removed features (range(), ternary, repeat, do while) or planned graphics/web/game modules.
- Check examples with python lumino.py path/to/example.lmno --check and run relevant regression tests with python -m unittest discover -s tests -v. Syntax checks do not prove runtime correctness.
- Preserve existing behavior and distinguish tested functionality from assumptions. Ask when uncertain.
