# sift — Regex Engine and grep-like CLI in C

`sift` is a small regular-expression engine built from scratch in C11, plus a command-line search tool similar to `grep`.

It supports a practical subset of regex syntax, compiles patterns into an internal AST and Thompson NFA, and searches text line by line. The project uses **no external regex libraries** — only the C standard library.

---

## Presentation Summary

- **Project:** `sift` (regex engine + CLI search tool)
- **Language:** C11
- **Core idea:** parse a regex pattern, compile it, then match it efficiently against text
- **Main components:** parser, AST, Thompson NFA matcher, and CLI
- **Why it matters:** demonstrates how real regex tools work internally (not just how to use them)
- **Status:** complete through Phase 9 (engine, CLI, tests, docs, demo)

---

## What `sift` Does

Given a pattern and input text, `sift` can:

- find lines that match a regular expression
- print matching line numbers
- print only the matched text
- count matches
- invert matches (show non-matching lines)
- search files or standard input
- recursively search directories
- show the parsed AST for a pattern (debug/learning view)

Example:

```powershell
.\sift.exe -n "foo|bar" tests\fixtures\sample.txt
```

Output:

```text
2:foo and bar
```

---

## Key Features

- Regex engine implemented from scratch in C
- Recursive-descent parser (pattern text -> AST)
- Thompson NFA construction + simulation (linear-time matching path)
- Leftmost-longest match behavior
- Line-oriented search (like common grep workflows)
- CLI flags: `-i`, `-v`, `-c`, `-n`, `-l`, `-o`, `-r`, `-h`, `--color=WHEN`
- AST debug output: `--ast PATTERN`
- Table-driven tests, parser fuzzer, and differential tests vs Python `re`

---

## Supported Regex Syntax

| Syntax | Meaning | Example |
|---|---|---|
| `abc` | Literal characters | `abc` matches `abc` |
| `.` | Any single character | `a.c` matches `abc` |
| `^` | Start-of-line anchor | `^error:` |
| `$` | End-of-line anchor | `world$` |
| `*` | Zero or more repetitions | `ab*c` |
| `+` | One or more repetitions | `ab+c` |
| `?` | Zero or one repetition | `colou?r` |
| `[abc]` | Character class | `[aeiou]` |
| `[^abc]` | Negated character class | `[^0-9]` |
| `[a-z]` | Character range | `[A-Za-z_]` |
| `\.` `\(` `\)` etc. | Escaped metacharacter | `\.` matches `.` |
| `\d` | Digit (`0-9`) | `\d+` |
| `\w` | Word char (`A-Z`, `a-z`, `0-9`, `_`) | `\w+` |
| `\s` | Whitespace (space, tab, CR, LF, FF, VT) | `\s+` |
| `|` | Alternation (OR) | `cat|dog` |
| `( ... )` | Grouping | `(ab)+` |

### Not supported (by design / not implemented)

- Backreferences (`\1`, etc.)
- Lookahead/lookbehind
- Non-regular PCRE extensions
- Counted repetition (`{m}`, `{m,n}`)
- Unicode/UTF-8 character classes (byte-oriented engine)

---

## Matching Semantics (Important)

| Behavior | `sift` behavior |
|---|---|
| Matching mode | Leftmost match; longest match at that position |
| Case sensitivity | Case-sensitive by default (`-i` for case-insensitive) |
| Anchors | `^` and `$` are line anchors |
| Input model | Line-oriented text processing |
| Invalid pattern | Prints error and exits with code `2` |
| Empty/zero-width cases | Handled explicitly to avoid infinite loops |

---

## Quick Start (One Command)

### PowerShell (recommended on Windows)

```powershell
.\run.ps1
```

This single command:
- builds `sift.exe` (via `build.bat`)
- launches the **OpenTUI** interface (when no arguments are passed) so you can type a regex and see it parsed live (AST)

Use the same command to run any `sift` query directly (no UI):

```powershell
.\run.ps1 --help
.\run.ps1 -n "foo|bar" tests\fixtures\sample.txt
.\run.ps1 -i "foo" tests\fixtures\sample.txt
.\run.ps1 -o "[0-9]+" tests\fixtures\sample.txt
```

### Command Prompt (cmd)

```bat
run.bat
run.bat --help
run.bat -n "foo|bar" tests\fixtures\sample.txt
```

> UI mode uses `@opentui/core`. The launcher uses Bun (`bun` if installed, otherwise `npx -y bun`) because OpenTUI native runtime is Bun-first. Node/npm are still used to install UI dependencies on first launch.

### Build only (optional)

```bat
.\build.bat
```

### Make (where `make` is available)

```sh
make
```

The Makefile provides targets such as `all`, `test`, `asan`, `clean`, and `run`.

> Note: In this Windows/MinGW environment, `run.bat` / `build.bat` are the verified paths.

---

## How to Run

### Basic syntax

```text
sift [OPTIONS] PATTERN [FILE...]
```

- If no file is given (or file is `-`), `sift` reads from standard input.
- Exit codes:
  - `0` = match found / lines selected
  - `1` = no match
  - `2` = error (invalid pattern, file error, bad arguments)

### Show help

```powershell
.\sift.exe --help
```

---

## CLI Options

| Option | Description |
|---|---|
| `-i` | Case-insensitive matching |
| `-v` | Invert match (print non-matching lines) |
| `-c` | Print only the number of matching lines |
| `-n` | Print line numbers |
| `-l` | Print only file names containing matches |
| `-o` | Print only the matched text (one match per line) |
| `-r` | Recurse into directories |
| `-h` | Show help |
| `--color=WHEN` | Color output: `always`, `auto`, `never` |
| `--ast PATTERN` | Print parsed AST for a pattern and exit |

---

## Usage Examples (with sample output)

### 1) Search a file with line numbers

```powershell
.\sift.exe -n "foo|bar" tests\fixtures\sample.txt
```

Output:

```text
2:foo and bar
```

### 2) Case-insensitive search

```powershell
.\sift.exe -i "foo" tests\fixtures\sample.txt
```

Output:

```text
foo and bar
FOO uppercase
```

### 3) Print only matched text (`-o`)

```powershell
.\sift.exe -o "[0-9]+" tests\fixtures\sample.txt
```

Output:

```text
123
456
```

### 4) Count matching lines (`-c`)

```powershell
.\sift.exe -c "foo" tests\fixtures\sample.txt
```

Output:

```text
1
```

### 5) Invert match (`-v`)

```powershell
"cat`ndog`nfox" | .\sift.exe -v "cat|dog"
```

Output:

```text
fox
```

### 6) Anchor match (`^`)

```powershell
"error: file missing`ninfo: ok`nerror: bad input" | .\sift.exe "^error:"
```

Output:

```text
error: file missing
error: bad input
```

### 7) Show the parsed AST (how the engine understands the pattern)

```powershell
.\sift.exe --ast "(cat|dog)+"
```

Output:

```text
PLUS
  ALT
    CAT
      CHAR c
      CAT
        CHAR a
        CHAR t
    CAT
      CHAR d
      CAT
        CHAR o
        CHAR g
```

This is useful for explaining the project because it shows the internal structure produced by the parser.

---

## OpenTUI UI (interactive regex parsing)

Run:

`powershell
.\run.ps1
`

When no CLI arguments are passed, un.ps1 launches a small OpenTUI app (ui/sift-ui.mjs) where you can:
- type a regex pattern live
- type sample text live to test against
- see a **plain-English explanation** of what the pattern means (audience-friendly)
- see a **step-by-step breakdown** of the regex
- see a **""Why it matches""** explanation (or why it doesn't)
- get **friendly error explanations** for invalid regex syntax
- pick preset demo patterns (arrow keys + Enter)
- see the parsed AST produced by sift.exe --ast <pattern>

This is designed for a live GALA demo (no pre-recorded flow required).
## Demo (for presentation)

A ready non-interactive demo script is also included:

```powershell
powershell -ExecutionPolicy Bypass -File .\demo.ps1
```

The demo shows:
- AST output
- a combined regex using `*`, `+`, `.`, class, and `|`
- case-insensitive matching (`-i`)
- only-matching output (`-o`)
- inverted matching (`-v`)

---

## How `sift` Works (Internal Design)

`sift` is built as a small pipeline, not one big function:

1. **CLI (`src/sift.c`)**
   - Parses command-line options and file arguments
   - Reads input line-by-line (stdin/files/directories)
   - Prints results (lines, counts, names, or matched spans)

2. **Parser (`src/parse.c`)**
   - Uses recursive descent to parse the regex pattern
   - Builds an Abstract Syntax Tree (AST) for the pattern
   - Reports syntax errors for malformed patterns

3. **AST (`src/ast.c`)**
   - Defines the internal node types (literal, class, alternation, repetition, anchors, etc.)
   - Supports debug printing (`--ast`) and memory cleanup

4. **NFA compiler + simulator (`src/nfa.c`)**
   - Converts the AST into a Thompson NFA (nondeterministic finite automaton)
   - Simulates the NFA to find matches in linear time relative to input/pattern size
   - Avoids catastrophic backtracking on pathological patterns like `(a+)+$`

5. **Search layer (`src/search.c`)**
   - Exposes a clean search API (`find` / `match at` / `search`)
   - Uses the NFA path when available (with fallback support)

6. **Legacy matcher (`src/matcher.c`)**
   - Early pointer-based matcher kept for compatibility and learning history

### Why the AST + NFA design is good

- The parser, data structure, and matcher are separated (easy to test and extend)
- The CLI does not depend on internal AST/NFA details (opaque `Regex` API)
- The NFA gives predictable performance for difficult regex cases

---

## Project Structure

```text
.
├── include/
│   ├── regex.h        # Public regex API (opaque Regex, compile/search/match)
│   └── nfa.h          # NFA structures/functions (internal engine)
├── src/
│   ├── sift.c         # CLI (argument parsing, file I/O, output modes)
│   ├── parse.c        # Recursive-descent parser + Regex compile/free
│   ├── ast.c          # AST construction/printing/free
│   ├── nfa.c          # Thompson NFA build + simulation
│   ├── search.c       # Search API and NFA dispatch
│   └── matcher.c      # Legacy matcher (early phases)
├── tests/
│   ├── test_regex.c   # Table-driven unit tests
│   ├── fuzz_parse.c   # Parser fuzz test
│   ├── diff_test.py   # Differential tests vs Python re
│   └── fixtures/      # Sample test input
├── build.bat          # Windows build script
├── Makefile           # Make targets (all/test/clean/run/asan)
├── demo.ps1           # Presentation/demo script
├── plan.md            # Project plan (phases)
├── phases.txt         # Phase log / implementation record
└── README.md          # Project documentation (this file)
```

---

## Testing and Validation

This project was validated with multiple layers of testing:

### 1) Unit tests (main correctness gate)

```bat
gcc -std=c11 -Wall -Wextra -Wpedantic -g -O0 -Iinclude tests\test_regex.c src\matcher.c src\ast.c src\parse.c src\search.c src\nfa.c -o tests\test_regex.exe
tests\test_regex.exe
```

Expected result:

```text
OK (0 failures)
```

### 2) Parser fuzzing (crash/robustness check)

```bat
gcc -std=c11 -Wall -Wextra -Wpedantic -g -O0 -Iinclude tests\fuzz_parse.c src\matcher.c src\ast.c src\parse.c src\search.c src\nfa.c -o tests\fuzz_parse.exe
tests\fuzz_parse.exe
```

Expected result includes:

```text
crashes=0
```

### 3) Differential tests vs Python `re`

```bat
python tests\diff_test.py
```

This compares behavior against Python's `re` on generated cases. Some mismatches are expected due to intentional semantic differences (line-oriented matching / anchor behavior).

### 4) Manual CLI/demo validation

```bat
.\build.bat
powershell -ExecutionPolicy Bypass -File .\demo.ps1
```

---

## Limitations

- Not a full PCRE engine (regular-expression subset only)
- No backreferences or lookaround features
- No `{m,n}` counted repetition syntax
- Byte-oriented (not Unicode-aware)
- Line-based CLI behavior differs from some Python `re` multiline behaviors

---

## Future Improvements

- Add counted repetition (`{m,n}`)
- Add more regex escapes and character classes
- Add capture groups / match extraction API
- Improve Unicode/UTF-8 support
- Add performance benchmarks and CI workflow
- Package release builds for multiple platforms

---

## What I Learned

- Building a regex engine becomes manageable when split into parser, AST, and matcher layers.
- A clean API boundary makes major internals changes safer (backtracking matcher -> Thompson NFA).
- Correct regex behavior depends on clear semantics (especially anchors, empty matches, and greedy matching).
- Testing is essential for language tools: unit tests, fuzzing, and differential comparisons catch different kinds of bugs.
- Good tooling/documentation (build scripts, demos, README) is part of making the project usable and presentable.

---

## Quick Demo Commands (Copy/Paste)

One command (build + demo):

```powershell
.\run.ps1
```

Same command, custom usage:

```powershell
.\run.ps1 --help
.\run.ps1 --ast "(cat|dog)+"
.\run.ps1 -n "foo|bar" tests\fixtures\sample.txt
.\run.ps1 -i "foo" tests\fixtures\sample.txt
.\run.ps1 -o "[0-9]+" tests\fixtures\sample.txt
```

(From Command Prompt you can use `run.bat ...` with the same arguments.)