# sift — a regex engine and grep clone in C

`sift` is a small regular-expression engine written from scratch in C11, with a grep-like command-line tool.
It uses no external regex libraries (only the C standard library).

## Build

```bat
.\build.bat
```

This produces `sift.exe` (MinGW/gcc). Compiler flags match the Makefile: `-std=c11 -Wall -Wextra -Wpedantic -g -O0 -Iinclude`.

On systems with `make` installed:

```sh
make
./sift --help
```

## Usage

```text
sift [OPTIONS] PATTERN [FILE...]
```

Search each line of each `FILE` for `PATTERN`. With no file, or with `-`, read standard input.

Options:

- `-i` case-insensitive match
- `-v` invert match (print non-matching lines)
- `-c` print only a count of matching lines
- `-n` prefix line numbers
- `-l` print only names of files with matches
- `-o` print only the matched text, one match per line
- `-r` recurse into directories
- `-h` show help
- `--color=WHEN` `always | auto | never` (default: `auto`)
- `--ast PATTERN` print the parsed AST and exit (debug)

Exit status: `0` = match selected, `1` = no match, `2` = error.

## Examples

```bat
.\sift.exe "ab+c" tests\fixtures\sample.txt
.\sift.exe -n "foo|bar" tests\fixtures\sample.txt
.\sift.exe -i "foo" tests\fixtures\sample.txt
.\sift.exe -o "[A-Za-z_][A-Za-z0-9_]*" src\sift.c
.\sift.exe --ast "(ab|c)*d"
```

PowerShell demo script:

```powershell
powershell -ExecutionPolicy Bypass -File .\demo.ps1
```

## Supported syntax

| Syntax | Meaning | Example |
|---|---|---|
| `abc` | literal characters | `abc` matches `abc` |
| `.` | any character (line-oriented input; sift reads lines) | `a.c` matches `abc` |
| `^` | start of line anchor | `^foo` |
| `$` | end of line anchor | `bar$` |
| `*` | zero or more | `ab*c` matches `ac`, `abc` |
| `+` | one or more | `ab+c` matches `abc`, `abbc` |
| `?` | zero or one | `colou?r` matches `color`, `colour` |
| `[abc]` | character class | `[aeiou]` |
| `[^abc]` | negated class | `[^0-9]` |
| `[a-z]` | range in class | `[A-Za-z_]` |
| `\` | escape metacharacter / class escape | `\.` matches a literal dot |
| `\d` `\w` `\s` | digit / word / whitespace class | `\d+` |
| `|` | alternation | `cat|dog` |
| `(...)` | grouping | `(ab)+` |

Notes:
- Matching is leftmost-longest within a line.
- Default is case-sensitive; `-i` enables case-insensitive matching.
- Malformed patterns report an error and exit with status `2`.
- `{n}` / `{n,m}` counted repetition is **not** implemented.

## Design

- `src/parse.c` — recursive-descent parser (regex text -> AST) and `Regex` compile/free.
- `src/ast.c` — AST node constructors, debug printer, and destructor.
- `src/nfa.c` — Thompson NFA builder + linear-time simulator (Phase 8 path).
- `src/search.c` — search API; dispatches to NFA when available, with AST backtracking fallback.
- `src/matcher.c` — legacy Phase 1-3 pointer matcher (kept for compatibility/tests).
- `src/sift.c` — CLI: argument parsing, file/stdin/recursive search, output modes, `--ast`.
- `include/regex.h` / `include/nfa.h` — public API and NFA types.

The regex engine is exposed through an opaque `Regex` API (`regex_compile` / `regex_find` / `regex_free` etc.), so the CLI does not depend on AST/NFA internals.

## Testing

```bat
gcc -std=c11 -Wall -Wextra -Wpedantic -g -O0 -Iinclude tests\test_regex.c src\matcher.c src\ast.c src\parse.c src\search.c src\nfa.c -o tests\test_regex.exe
tests\test_regex.exe

gcc -std=c11 -Wall -Wextra -Wpedantic -g -O0 -Iinclude tests\fuzz_parse.c src\matcher.c src\ast.c src\parse.c src\search.c src\nfa.c -o tests\fuzz_parse.exe
tests\fuzz_parse.exe

python tests\diff_test.py
```

Expected: unit tests print `OK (0 failures)`; fuzzer reports `crashes=0`.

`tests/diff_test.py` compares sift with Python `re`. Remaining mismatches are by-design differences from sift's line-oriented matching/anchor semantics.

## Limitations

- No backreferences, lookaround, or other non-regular PCRE features.
- The legacy/backtracking path is exponential in the worst case; the main compiled search path uses a Thompson NFA for linear-time matching.
- Byte-oriented matching (no Unicode/UTF-8 character classes).
- No counted repetition (`{m,n}`) and no capture-group API.

## What I learned

- A small regex engine is much easier to extend when parsing, representation (AST), and matching are separate modules.
- The opaque `Regex` API let me replace the matcher (backtracking AST -> Thompson NFA) without rewriting the CLI.
- Leftmost-longest matching and zero-width cases (`*`/empty matches) need explicit rules, not ad-hoc fixes.
- Differential testing against Python `re` is useful, but only after defining which semantics intentionally differ.
- “Done” for a C project includes build scripts, tests, and docs — not just code that works once.
