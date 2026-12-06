# sift — regex engine + grep clone in C

A C11 regex engine (parser → AST → matcher) and a `grep`-like CLI (`sift`). Single dependency: the C standard library.

## Build

`make` is **not on PATH** in this environment (it exists at `E:\usr\bin\make.exe`). Use `.\build.bat` instead:

```
.\build.bat
```

This compiles `src/sift.c src/matcher.c src/ast.c src/parse.c src/search.c` into `sift.exe`.

Compiler flags (from `build.bat` and `Makefile`):
```
-std=c11 -Wall -Wextra -Wpedantic -g -O0 -Iinclude
```

Build artifacts (`*.o`, `*.exe`) are gitignored. Don't commit them.

## Run tests

`make test` doesn't work without `make` on PATH. Run the test binary directly:

```
tests\test_regex.exe
```

Expected output: `OK (0 failures)`.

## Run fuzzer

```
tests\fuzz_parse.exe
```

Expected output: `accepted=... rejected=... crashes=0`.

## Differential test (vs Python `re`)

```
python tests\diff_test.py
```

Runs ~2000 generated cases comparing `sift` against Python's `re`. All mismatches are legitimate by-design differences (sift skips zero-length matches; `\s`, `.`, `^` newline semantics differ from Python by design).

## Sanitizers

ASan/UBSan are **not available** in this MinGW toolchain (`-lasan` / `-lubsan` not found). The `asan` Makefile target will fail to link. Use `-fanalyzer` static analysis instead if needed.

## Phase tracking

`phases.txt` is the phase log / build report. It was previously inaccurate (claimed Phase 6 was committed under a fake hash `a1b2c3d` that doesn't exist). Always verify against `git log` before assuming a phase is done.

Completed phases (verified in git):
- Phase 5 — `7d1151a` AST matcher with alternation and groups
- Phase 6 — `06bead8` sift CLI (grep clone)
- Phase 7 — `d9541ce` tests, fuzzing, sanitizers

Not started: Phase 8 (Thompson NFA), Phase 9 (polish, docs, demo).

## Source layout

- `include/regex.h` — public API (legacy matcher + AST + opaque `Regex` + Phase 5 search API)
- `src/sift.c` — CLI main
- `src/matcher.c` — Phase 1-3 pointer matcher (legacy, kept working)
- `src/ast.c` — Phase 4 AST constructors/printer/destructor
- `src/parse.c` — Phase 4 recursive-descent parser
- `src/search.c` — Phase 5 AST matcher (PosSet, leftmost-longest, zero-width guard)
- `tests/test_regex.c` — table-driven unit tests for all phases
- `tests/fuzz_parse.c` — Phase 7 parser fuzzer
- `tests/diff_test.py` — Phase 7 differential test vs Python `re`
- `tests/fixtures/sample.txt` — sample input

## Repo conventions

- C11, warnings-as-errors mindset (`-Wall -Wextra -Wpedantic`). Fix every warning.
- Commit at the end of every phase. Never leave the repo broken.
- `phases.txt` and `plan.md` live in the repo and double as design docs.
- No external libraries. No `getopt` (parse argv manually for portability/learning).
- Branch: `main`, pushed to `origin`.
