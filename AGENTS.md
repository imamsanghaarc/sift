# sift — regex engine + grep clone in C

C11 regex engine (parser -> AST -> NFA/backtracking matchers) and a `grep`-like CLI (`sift`). Single dependency: the C standard library.

## Build / verify (Windows / MinGW, this environment)

- `make` is **not on PATH** here (it exists at `E:\usr\bin\make.exe`). Use `.\build.bat` as the default build.
- `.\build.bat` compiles: `src\sift.c src\matcher.c src\ast.c src\parse.c src\search.c src\nfa.c` -> `sift.exe`.
- Compiler flags (match `Makefile`): `-std=c11 -Wall -Wextra -Wpedantic -g -O0 -Iinclude`. Fix warnings; don't add deps/`getopt`.
- Build artifacts (`*.o`, `*.exe`) are gitignored; do not commit them.

Manual test/fuzz builds when not using `make` (include `src\nfa.c`):
- Tests: `gcc -std=c11 -Wall -Wextra -Wpedantic -g -O0 -Iinclude tests\test_regex.c src\matcher.c src\ast.c src\parse.c src\search.c src\nfa.c -o tests\test_regex.exe` then `tests\test_regex.exe` (expected `OK (0 failures)`).
- Fuzzer: `gcc -std=c11 -Wall -Wextra -Wpedantic -g -O0 -Iinclude tests\fuzz_parse.c src\matcher.c src\ast.c src\parse.c src\search.c src\nfa.c -o tests\fuzz_parse.exe` then `tests\fuzz_parse.exe` (expected `crashes=0`).
- Differential (Python): `python tests\diff_test.py` (compares against Python `re`; known by-design mismatches remain: line/anchor/`\s`/`.` semantics differ because sift is line-oriented; script currently exits nonzero when mismatches are reported).

## Toolchain quirks

- ASan/UBSan are not available in this MinGW toolchain (`-lasan`/`-lubsan` missing), so `make asan` will fail to link.
- On PowerShell, prefer `;` over `&&` for command chaining if compatibility matters.

## Source map (what actually matters)

- `include/regex.h` — public API (legacy `regex_match` + AST compile/print + opaque `Regex` search/find API + NFA accessors).
- `src/parse.c` — recursive-descent parser; owns `struct Regex` (AST + compiled NFA) and compile/free/accessors.
- `src/nfa.c` / `include/nfa.h` — Thompson NFA builder + simulator (Phase 8). Linear-time simulation; used by search when `regex_has_nfa()` is true.
- `src/search.c` — Phase 5 AST backtracking matcher (`PosSet`) plus dispatch to NFA for `regex_find`/`regex_find_from`/`regex_match_at` when available.
- `src/matcher.c` — legacy Phase 1-3 pointer matcher; `regex_match()` still uses this path (keeps old middle-`^`/`$` literal behavior). Don't break it.
- `src/sift.c` — CLI (`sift`): manual argv parsing, file/stdin/recursive search, `--ast`, color/count/line-number/only-matching modes.
- `tests/test_regex.c` — table-driven tests across phases (main correctness gate).
- `tests/fuzz_parse.c` / `tests/diff_test.py` — parser fuzz + differential check vs Python `re`.
- `plan.md` / `phases.txt` — design plan and phase log (docs, not executable truth).

## Repo conventions / gotchas

- `phases.txt` is useful context but has had stale/inaccurate entries before (and some encoding corruption). Verify phase/commit claims against `git log` before trusting or updating.
- Current verified phase commits: Phase 6 `06bead8`, Phase 7 `d9541ce`, Phase 8 `f3a1ff2` (plus docs commits). Phase 9 is not done.
- Preserve the opaque-`Regex` API boundary: parser/AST/NFA/CLI evolve behind it; avoid leaking internals into the CLI.
- No external libraries. Keep changes small and compatible with the existing C11/MinGW setup.
- Branch is `main` (tracks `origin/main`).
