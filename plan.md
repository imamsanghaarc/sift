# `sift` — Build a Regex Engine + grep Clone in C

> A complete, first-timer-friendly project plan.
> Everything you need to know, split into phases, with acceptance checks at every step.

---

## Table of contents

1. [How to use this plan](#1-how-to-use-this-plan)
2. [Project at a glance](#2-project-at-a-glance)
3. [Concepts you need first (plain English)](#3-concepts-you-need-first-plain-english)
4. [Your environment (already checked)](#4-your-environment-already-checked)
5. [Repository layout](#5-repository-layout)
6. [Architecture and data flow](#6-architecture-and-data-flow)
7. [The regex language we will support](#7-the-regex-language-we-will-support)
8. [Phase map (categories)](#8-phase-map-categories)
9. [Category A — Foundation](#category-a--foundation)
   - [Phase 0 — Setup, build, and workflow](#phase-0--setup-build-and-workflow)
10. [Category B — Core engine, warm-up](#category-b--core-engine-warm-up)
    - [Phase 1 — The 30-line matcher](#phase-1--the-30-line-matcher)
    - [Phase 2 — Quantifiers and escapes](#phase-2--quantifiers-and-escapes)
    - [Phase 3 — Character classes](#phase-3--character-classes)
11. [Category C — Core engine, real design](#category-c--core-engine-real-design)
    - [Phase 4 — Parser and AST](#phase-4--parser-and-ast)
    - [Phase 5 — Alternation, groups, and the full matcher](#phase-5--alternation-groups-and-the-full-matcher)
12. [Category D — The product (CLI)](#category-d--the-product-cli)
    - [Phase 6 — The `sift` command-line tool](#phase-6--the-sift-command-line-tool)
13. [Category E — Quality and hardening](#category-e--quality-and-hardening)
    - [Phase 7 — Testing, fuzzing, and memory safety](#phase-7--testing-fuzzing-and-memory-safety)
14. [Category F — Advanced / stretch](#category-f--advanced--stretch)
    - [Phase 8 — Thompson NFA (linear-time engine)](#phase-8--thompson-nfa-linear-time-engine)
15. [Category G — Delivery](#category-g--delivery)
    - [Phase 9 — Polish, docs, and demo](#phase-9--polish-docs-and-demo)
16. [14-day schedule](#16-14-day-schedule)
17. [Golden rules for a first-timer](#17-golden-rules-for-a-first-timer)
18. [Common beginner mistakes](#18-common-beginner-mistakes)
19. [When you get stuck](#19-when-you-get-stuck)
20. [Definition of done / self-grading rubric](#20-definition-of-done--self-grading-rubric)
21. [Appendix A — Grammar reference](#appendix-a--grammar-reference)
22. [Appendix B — Makefile and build fallback](#appendix-b--makefile-and-build-fallback)
23. [Appendix C — Test cases by phase](#appendix-c--test-cases-by-phase)
24. [Appendix D — Debugging with gdb](#appendix-d--debugging-with-gdb)
25. [Appendix E — Memory ownership checklist](#appendix-e--memory-ownership-checklist)
26. [Appendix F — Glossary](#appendix-f--glossary)
27. [Appendix G — Resources](#appendix-g--resources)

---

## 1. How to use this plan

Read this document **once, end to end**, before writing code. Then work through it one phase at a time.

Rules for following the plan:

- **Never skip a "Done when" checklist.** It is the gate to the next phase.
- **Every phase ends with a program that compiles and runs.** No phase leaves the repo broken.
- **Commit to git at the end of every phase.** If something breaks later, you can return.
- **If you run out of time, cut features — never cut tests.**
- The plan is designed so that **Phase 1 alone is already a working regex engine**. Everything after that is a series of upgrades.

Time budget: 14 working days, with 2 buffer days. If you have more than two weeks, use the buffer to do Phase 8.

---

## 2. Project at a glance

**What you are building:** a regular-expression engine written from scratch in C, plus a `grep`-like command-line tool called `sift` that uses it.

**Two deliverables:**

1. `libregex` — a small library that turns a pattern string into a matcher.
2. `sift` — a CLI that searches files using your engine.

**Final demo you should be able to give:**

```bash
# find lines containing an email-like pattern
sift -n "[a-z]+@[a-z]+\.[a-z]+" contacts.txt

# case-insensitive, recursive, with match highlighting
sift -i -r --color=always "TODO|FIXME" src/

# count matches, like grep -c
sift -c "error" server.log

# print only the matched text, like grep -o
sift -o "[0-9]{3}-[0-9]{4}" notes.txt
```

**Non-goals (do NOT attempt in v1):**

- Backreferences (`\1`), lookahead/lookbehind (`(?=...)`), lazy quantifiers (`*?`).
- Unicode / UTF-8 character classes.
- Capturing groups that return substrings (you may add *non-capturing* grouping only).
- Being faster than `grep`. Correct and clear beats fast for this project.

**Why this project is strong:**

- It is **self-contained**: only the C standard library.
- It connects directly to your **Theory** course: regular languages, NFA/DFA, the pumping lemma.
- It has a **visible demo** (colored matches, real files).
- It has **clean milestones**: you can stop at any phase and still have something honest to submit.

---

## 3. Concepts you need first (plain English)

Read this section slowly. If a term is unfamiliar, look it up in Appendix F.

### 3.1 Compiling and linking

Your `.c` files are text. The compiler turns each into an object file (`.o`), and the linker joins them into an executable (`sift.exe`). A `Makefile` automates these commands so you type `make` instead of long `gcc` lines.

- `gcc -c file.c -o file.o` → compile only
- `gcc file.o other.o -o program` → link
- `gcc file.c -o program` → compile + link in one step (fine for small projects)

### 3.2 C strings are arrays of `char` ending in `'\0'`

`"abc"` is stored as `'a' 'b' 'c' '\0'`. Every string function relies on that zero terminator. When you walk a string with a pointer, you stop when `*p == '\0'`.

### 3.3 Pointers are just addresses

A regex matcher is mostly **pointer arithmetic**: `text` points at the current character; `text + 1` points at the next one. Two pointers into the same string can be compared and subtracted. This is the core mental model for the whole project.

### 3.4 Recursion and the call stack

A recursive function calls itself on a smaller input. `matchhere("a*b", "aaab")` will call `matchhere("b", "aaab")`, then `matchhere("b", "aab")`, and so on. Each call is a stack frame. When you debug, the **backtrace** (`bt` in gdb) shows these frames — it literally shows your matcher thinking.

### 3.5 Memory ownership

`malloc` gives you memory; `free` returns it. Rule for this project: **whoever allocates, frees**. If a function returns a `char *`, the caller frees it (document this in the header comment). Never use a pointer after freeing it.

### 3.6 Backtracking vs. automata

- **Backtracking engine:** try a path; if it fails, go back and try another. Easy to write, can be slow in pathological cases.
- **Automaton engine (NFA/DFA):** convert the pattern into a state machine and run it in one pass. Linear time, harder to build.

Phase 1–7 build a backtracking engine. Phase 8 is the automaton upgrade.

### 3.7 Formal grammar (EBNF)

A grammar describes the shape of valid input. Example:

```
regex  := alternation
alt    := concat ('|' concat)*
concat := repeat*
repeat := atom ('*' | '+' | '?')*
atom   := '(' regex ')' | '.' | '^' | '$' | '[' class ']' | escaped | CHAR
```

This says: a regex is an alternation; an alternation is one or more concatenations separated by `|`; etc. The parser in Phase 4 is a direct translation of this grammar.

### 3.8 What "regular" means

Regular expressions describe **regular languages** — the same languages finite automata accept. They **cannot** count arbitrarily (e.g. "n `a`s followed by n `b`s"). That is why backreferences are not truly regular, and why the pumping lemma can prove a language is not regular. You will use this in your Theory course.

---

## 4. Your environment (already checked)

I inspected your machine. Here is what is installed:

| Tool | Status | Path |
|---|---|---|
| `gcc` | ✅ 16.2.0 (MSYS2 UCRT64) | `E:\ucrt64\bin\gcc.exe` |
| `gdb` | ✅ | `E:\ucrt64\bin\gdb.exe` |
| `git` | ✅ | `E:\Git\cmd\git.exe` |
| `python` | ✅ 3.14 | `C:\Users\nemat\AppData\Local\Programs\Python\Python314\python.exe` |
| `wsl` | ✅ | `C:\WINDOWS\system32\wsl.exe` |
| `make` | ❌ not found | — |
| `valgrind` | ❌ not found (normal on Windows) | — |

### 4.1 Install `make` (recommended)

Open the **MSYS2 UCRT64** terminal (not PowerShell) and run:

```bash
pacman -S make
```

Then verify in PowerShell:

```powershell
make --version
```

If the command is still not found, add `E:\ucrt64\bin` to your `PATH`, or just use the `build.bat` fallback in Appendix B. A Makefile is nicer, but not mandatory.

> If you cannot install make, **do not stop**. Appendix B has a working `build.bat`.

### 4.2 Verify the compiler

```powershell
gcc --version
```

Expected: a line starting with `gcc.exe (Rev7, Built by MSYS2 project) 16.2.0`.

### 4.3 Editor

VS Code with the **C/C++** extension (Microsoft). Set the compiler path to `E:\ucrt64\bin\gcc.exe`. Optional but useful: add a `tasks.json` that runs `make`.

### 4.4 Sanitizers on Windows (important caveat)

MinGW's AddressSanitizer support can be incomplete. Try:

```powershell
gcc -fsanitize=address,undefined -g -o test.exe tests\test_regex.c src\*.c
```

- If it links and runs, great — use it in Phase 7.
- If it fails, use **WSL** for a valgrind run (`sudo apt install valgrind`), or rely on careful review + `-fstack-protector-all`.

Never let sanitizer trouble block you. It is a Phase 7 concern.

---

## 5. Repository layout

Create this structure. Don't create every file at once; add files as phases need them.

```
Theory/
├── plan.md                 ← this file
├── README.md               ← written in Phase 9
├── Makefile                ← Phase 0
├── .gitignore              ← Phase 0
├── include/
│   └── regex.h             ← public API (Phase 1+)
├── src/
│   ├── matcher.c           ← Phase 1–3 (pointer matcher)
│   ├── parse.c             ← Phase 4 (parser → AST)
│   ├── ast.c               ← Phase 4 (AST alloc/print/free)
│   ├── match_ast.c         ← Phase 5 (AST matcher)
│   └── sift.c              ← Phase 6 (CLI main)
└── tests/
    ├── test_regex.c        ← Phase 1+ unit tests
    ├── fixtures/
    │   ├── sample.txt
    │   ├── emails.txt
    │   └── tricky.csv
    └── fuzz_parse.c        ← Phase 7
```

Add a `.gitignore`:

```gitignore
*.o
*.exe
sift
test_regex
fuzz_parse
.vscode/
```

> Keep `plan.md` in the repo. It doubles as a design document and shows your process.

---

## 6. Architecture and data flow

```
                 ┌──────────────────────────────┐
  pattern.txt ──▶│  Parser (parse.c)            │
                 │  string → AST                │
                 └──────────────┬───────────────┘
                                │
                                ▼
                 ┌──────────────────────────────┐
                 │  AST (ast.c)                 │
                 │  nodes: CHAR, STAR, CAT, ... │
                 └──────────────┬───────────────┘
                                │
                                ▼
      input file ──▶┌───────────────────────────┐
                    │  Matcher (match_ast.c)    │
                    │  AST × text → match/no    │
                    └──────────────┬────────────┘
                                   │
                                   ▼
                    ┌───────────────────────────┐
                    │  CLI (sift.c)             │
                    │  files, flags, color      │
                    └───────────────────────────┘
```

**Pipeline for one line of input:**

1. Compile the pattern **once** at startup.
2. For each line, run the matcher.
3. If it matches (and `-v` is off), print/highlight the line.

This separation is the most important design decision. Do **not** re-parse the pattern for every line.

---

## 7. The regex language we will support

### 7.1 v1 feature set (the target)

| Syntax | Meaning | Example matches |
|---|---|---|
| `abc` | literal characters | `abc` |
| `.` | any character except newline | `a.c` → `abc`, `axc` |
| `^` | start of line | `^foo` |
| `$` | end of line | `bar$` |
| `*` | zero or more of previous atom | `ab*c` → `ac`, `abc`, `abbbc` |
| `+` | one or more of previous atom | `ab+c` → `abc`, `abbc` |
| `?` | zero or one of previous atom | `colou?r` → `color`, `colour` |
| `[...]` | character class | `[aeiou]` |
| `[^...]` | negated class | `[^0-9]` |
| `[a-z]` | range | `[a-zA-Z]` |
| `\` | escape next metacharacter | `\.` matches a literal dot |
| `\d` `\w` `\s` | digit / word / whitespace | `\d+` |
| `|` | alternation | `cat|dog` |
| `(` `)` | grouping (non-capturing) | `(ab)+` |
| `{n}` `{n,}` `{n,m}` | repetition counts (stretch) | `a{2,4}` |

### 7.2 Semantics decisions (write these down and never change them mid-project)

| Question | Decision |
|---|---|
| `.` matches newline? | **No** (like grep line mode) |
| `^` / `$` | **Line** anchors, not whole-file |
| Matching strategy | **Leftmost-longest** (greedy) |
| Empty regex | Matches every line |
| Case sensitivity | Case-sensitive by default; `-i` turns it off |
| Max pattern length | Whatever fits in memory; document it |
| Malformed pattern (e.g. `[abc`) | Print an error, exit code 2 |

Write this table into `README.md` in Phase 9. Ambiguity is where beginner projects lose marks.

### 7.3 Internal representation (Phase 4+)

```c
typedef enum {
    N_CHAR,    /* single literal character          */
    N_ANY,     /* .                                 */
    N_CLASS,   /* [...]                             */
    N_STAR,    /* child*                            */
    N_PLUS,    /* child+   (or desugar to STAR)     */
    N_OPT,     /* child?   (or desugar to ALT/empty)*/
    N_CAT,     /* left then right                   */
    N_ALT,     /* left or right                     */
    N_BOL,     /* ^                                 */
    N_EOL      /* $                                 */
} NodeType;

typedef struct Node {
    NodeType type;
    char     ch;              /* N_CHAR */
    char     cls[256];        /* N_CLASS: 1 if byte matches     */
    int      negated;         /* N_CLASS                        */
    struct Node *left;        /* CAT, ALT, STAR/PLUS/OPT child  */
    struct Node *right;       /* CAT, ALT                       */
} Node;
```

> Using `char cls[256]` is a beginner-friendly way to represent a class: a lookup table. `cls['a'] == 1` means `a` is in the class. It is fast and trivial to implement.

---

## 8. Phase map (categories)

```
Category A  Foundation            Phase 0
Category B  Core engine (warm-up) Phase 1 → 2 → 3
Category C  Core engine (design)  Phase 4 → 5
Category D  Product / CLI         Phase 6
Category E  Quality & hardening   Phase 7
Category F  Advanced / stretch    Phase 8   (optional)
Category G  Delivery              Phase 9
```

Dependencies:

```
P0 ──▶ P1 ──▶ P2 ──▶ P3 ──▶ P4 ──▶ P5 ──▶ P6 ──▶ P7 ──▶ P9
                                             └──▶ P8 (optional, before P9)
```

Each phase below has the same structure:

- **Goal** — one sentence.
- **You will learn** — the skills.
- **Tasks** — a checklist.
- **Design / code sketch** — enough to start, not the full answer.
- **Pitfalls** — what usually goes wrong.
- **Done when** — the acceptance gate.

---

# Category A — Foundation

## Phase 0 — Setup, build, and workflow

**Goal:** a repository that builds a "hello" program with one command.

**You will learn:** compiler flags, object files, Makefiles, git, gdb basics.

**Time:** 0.5–1 day.

### Tasks

- [ ] Create the folder structure from Section 5 (empty files are fine).
- [ ] Write `src/sift.c` with a `main` that prints `sift 0.1`.
- [ ] Write `Makefile` (copy Appendix B) **or** `build.bat` if `make` is unavailable.
- [ ] Build with `make` and run `./sift`.
- [ ] Create `.gitignore`.
- [ ] `git init`, `git add .`, `git commit -m "Phase 0: project skeleton"`.
- [ ] Build once with warnings on: `gcc -std=c11 -Wall -Wextra -Wpedantic ...`. Fix every warning.
- [ ] Build once with `-g` and run under `gdb`: set a breakpoint, print a variable, continue.

### Design / code sketch

```c
/* src/sift.c */
#include <stdio.h>

int main(void) {
    printf("sift 0.1\n");
    return 0;
}
```

Compile flags you will use for the whole project:

```text
-std=c11 -Wall -Wextra -Wpedantic -g -O0 -Iinclude
```

Add `-fsanitize=address,undefined` for the sanitizer build in Phase 7.

### Pitfalls

- **`make` not found** → install it, or use `build.bat` from Appendix B. Do not get stuck here.
- **Warnings ignored** → uninitialized variables and sign-compare warnings are real bugs. Treat warnings as errors while learning (`-Werror`).
- **Committing build artifacts** → `.gitignore` first.

### Done when

- [ ] `make` (or `build.bat`) produces `sift.exe`.
- [ ] Running it prints `sift 0.1`.
- [ ] `git status` is clean after a commit.
- [ ] You can set a gdb breakpoint and step one line.

---

# Category B — Core engine, warm-up

The goal of this category is to get a **working matcher fast**, so you understand the idea before designing anything fancy. Do not over-engineer here. This is the scaffold you will replace in Phase 4.

## Phase 1 — The 30-line matcher

**Goal:** support literals, `.`, `*`, `^`, `$` — the complete engine in miniature.

**You will learn:** pointer walking, recursion, greedy matching, how `*` really works.

**Time:** 1–2 days.

### Tasks

- [ ] Create `include/regex.h` with `int regex_match(const char *pattern, const char *text);`
- [ ] Implement the three functions below in `src/matcher.c`.
- [ ] Add a `main` that takes `argv[1] = pattern`, `argv[2] = text` and prints `match` / `no match`.
- [ ] Test the cases in Appendix C, Phase 1.
- [ ] Commit: `Phase 1: core matcher (literals, ., *, ^, $)`.

### Design / code sketch

This is the Kernighan & Pike matcher (*The Practice of Programming*). Type it yourself; do not copy-paste. Then trace it by hand.

```c
/* regex.h */
#ifndef REGEX_H
#define REGEX_H
int regex_match(const char *pattern, const char *text);
#endif
```

```c
/* src/matcher.c */
#include <string.h>
#include "regex.h"

/* matchhere: does the pattern match at the START of text? */
static int matchhere(const char *re, const char *text) {
    if (re[0] == '\0') return 1;                    /* empty pattern matches */
    if (re[1] == '*') return matchstar(re[0], re + 2, text);
    if (re[0] == '$' && re[1] == '\0') return *text == '\0';
    if (*text != '\0' && (re[0] == '.' || re[0] == *text))
        return matchhere(re + 1, text + 1);
    return 0;
}

/* matchstar: c* at the start of text; greedy, but also tries zero */
static int matchstar(char c, const char *re, const char *text) {
    do {
        if (matchhere(re, text)) return 1;          /* try the rest here */
    } while (*text != '\0' && (*text++ == c || c == '.'));
    return 0;
}

/* match: search for the pattern anywhere in text */
int regex_match(const char *re, const char *text) {
    if (re[0] == '^')
        return matchhere(re + 1, text);
    do {
        if (matchhere(re, text)) return 1;
    } while (*text++ != '\0');
    return 0;
}
```

**Trace exercise (do this on paper):** `pattern = "a*b"`, `text = "aaab"`.

| Call | `re` | `text` | Result |
|---|---|---|---|
| `matchhere` | `a*b` | `aaab` | sees `re[1]=='*'` → `matchstar('a',"b","aaab")` |
| `matchstar` | — | `aaab` | tries `matchhere("b","aaab")` → 0, consumes `a` |
| `matchstar` | — | `aab` | tries `matchhere("b","aab")` → 0, consumes `a` |
| … | … | … | eventually `text="b"` |
| `matchstar` | — | `b` | `matchhere("b","b")` → 1 |

That table is the entire algorithm. If you can reproduce it, you understand `*`.

### Pitfalls

- **`$` only at the very end** — `re[0]=='$' && re[1]=='\0'`. A `$` in the middle is treated as a literal in this version. Document it.
- **`matchstar` must try zero occurrences first.** If you consume before checking, `b*` will fail on `""`.
- **`^` handled once, outside the loop.** If you check `^` inside `matchhere`, it will fail on later offsets.
- **`.` matching `'\0'`** — always guard `*text != '\0'` before comparing.
- **Infinite recursion** — do not add features before the base case is correct.

### Done when

- [ ] `sift "a*b" "aaab"` prints `match`.
- [ ] `sift "a*b" "ac"` prints `no match`.
- [ ] `sift "^ab" "xab"` prints `no match`.
- [ ] `sift "ab$" "xab"` prints `match`.
- [ ] `sift "a.b" "axb"` prints `match`.
- [ ] All Phase 1 cases in Appendix C pass.

---

## Phase 2 — Quantifiers and escapes

**Goal:** add `+`, `?`, and `\` escapes to the warm-up matcher.

**You will learn:** desugaring, operator precedence, why escapes complicate pointer patterns.

**Time:** 1 day.

### Tasks

- [ ] Add `+` and `?` handling in `matchhere`.
- [ ] Add escape handling for `\.` `\*` `\+` `\?` `\\` `\^` `\$`.
- [ ] Decide the precedence: a quantifier applies to the **single preceding atom**.
- [ ] Test all Appendix C Phase 2 cases.
- [ ] Commit: `Phase 2: +, ?, and escapes`.

### Design / code sketch

Add these **before** the `re[1] == '*'` check, in this order:

```c
/* escape first: \x matches literal x */
if (re[0] == '\\' && re[1] != '\0')
    return (*text == re[1] && matchhere(re + 2, text + 1));
```

For `?`:

```c
if (re[1] == '?')
    return matchhere(re + 2, text) ||
           (*text != '\0' && (re[0] == '.' || re[0] == *text) &&
            matchhere(re + 2, text + 1));
```

For `+`:

```c
static int matchplus(char c, const char *re, const char *text) {
    /* one or more: consume at least one, then behave like * */
    while (*text != '\0' && (*text++ == c || c == '.')) {
        if (matchhere(re, text)) return 1;
    }
    return 0;
}
```

and inside `matchhere`:

```c
if (re[1] == '+') return matchplus(re[0], re + 2, text);
```

**Order matters.** Check escape, then `*`, then `+`, then `?`, then `$`, then a normal character.

### Pitfalls

- **Order of checks.** If you check `re[1] == '*'` before handling `\`, then `\*` will be misread.
- **Quantifier after a class or group** — this pointer matcher cannot handle `[abc]*` or `(ab)*` cleanly. That is expected; it is the reason Phase 4 exists. Do not hack around it.
- **`?` on an empty match** — make sure `matchhere(re+2, text)` is tried first.
- **Double escape** — `\\` must match a single backslash.

### Done when

- [ ] `sift "ab+c" "abbc"` matches; `sift "ab+c" "ac"` does not.
- [ ] `sift "colou?r" "color"` and `"colour"` both match.
- [ ] `sift "a\.b" "a.b"` matches; `sift "a\.b" "axb"` does not.
- [ ] All Appendix C Phase 2 cases pass.

---

## Phase 3 — Character classes

**Goal:** support `[abc]`, `[^0-9]`, `[a-zA-Z]`, and `\d` `\w` `\s`.

**You will learn:** lookup tables, ranges, negation, parsing small sub-languages.

**Time:** 1 day.

### Tasks

- [ ] Write `int class_match(const char *class_start, char c, const char **after);`
- [ ] Support ranges `a-z`, negation `^`, and literal `]` as the first member.
- [ ] Add `\d` `\w` `\s` as shorthand (translate to classes at match time).
- [ ] Handle an unclosed class as an error (return an error to the caller).
- [ ] Test Appendix C Phase 3 cases.
- [ ] Commit: `Phase 3: character classes`.

### Design / code sketch

A class is a mini-parser. `class_start` points at `[`. On success, `*after` points just past `]`.

```c
#include <ctype.h>

static int class_match(const char *re, unsigned char c, const char **after) {
    int negate = 0, matched = 0;
    re++;                                   /* skip '[' */
    if (*re == '^') { negate = 1; re++; }
    if (*re == ']') {                       /* literal ']' as first char */
        if (c == ']') matched = 1;
        re++;
    }
    while (*re != '\0' && *re != ']') {
        if (re[1] == '-' && re[2] != '\0' && re[2] != ']') {
            if (c >= (unsigned char)re[0] && c <= (unsigned char)re[2])
                matched = 1;
            re += 3;
        } else {
            if (c == (unsigned char)re[0]) matched = 1;
            re++;
        }
    }
    if (*re != ']') return -1;              /* unclosed class: error */
    *after = re + 1;
    return matched != negate;
}
```

Test it standalone first:

```c
const char *after;
printf("%d\n", class_match("[a-c]", 'b', &after));  /* 1 */
printf("%d\n", class_match("[^0-9]", 'x', &after)); /* 1 */
```

Then wire it into `matchhere`. Because the class length is dynamic, you need to find `]` **before** checking for a following quantifier:

```c
if (re[0] == '[') {
    const char *after;
    int ok = class_match(re, (unsigned char)*text, &after);
    if (ok < 0) { /* malformed pattern */ }
    if (ok && *text != '\0') {
        if (*after == '*') return matchstar_class(re, after + 1, text); /* generalize */
        return matchhere(after, text + 1);
    }
    return 0;
}
```

> **Warning:** supporting `[abc]*` requires generalizing `matchstar` to accept "a matcher", not just a char. This is the point where the pointer design starts to strain. You have two choices:
>
> 1. Implement a `match_atom(re, text, &next_re)` helper and a generic `star(atom_fn, ...)`.
> 2. **Recommended:** stop here, accept the limitation, and rewrite properly in Phase 4.
>
> The plan recommends option 2. Phase 3's job is to teach classes, not to perfect the architecture.

### Pitfalls

- **`]` as the first character** is literal, not the end of the class.
- **`-` at the start or end** is literal (`[-a]`, `[a-]`).
- **Unclosed class** — must be an error, not an infinite loop.
- **Signed `char`** — cast to `unsigned char` before comparing, or bytes ≥ 128 misbehave.
- **Escapes inside classes** (`[\]]`) — optional; if unsupported, document it.

### Done when

- [ ] `sift "[aeiou]" "e"` matches.
- [ ] `sift "[^0-9]" "5"` does not match; `sift "[^0-9]" "x"` does.
- [ ] `sift "[a-c]+x" "abcx"` matches.
- [ ] `sift "[abc" "a"` prints an error (exit code 2).
- [ ] All Appendix C Phase 3 cases pass.

---

# Category C — Core engine, real design

Now we replace the pointer matcher with a proper **parser → AST → matcher** pipeline. This is the intellectual heart of the project. Take your time here.

## Phase 4 — Parser and AST

**Goal:** turn a pattern string into a tree that represents its structure.

**You will learn:** recursive-descent parsing, EBNF → code, tree data structures, memory ownership.

**Time:** 2–3 days.

### Tasks

- [ ] Write `include/regex.h` with the AST types and the public API (`regex_compile`, `regex_free`, `regex_match_line`).
- [ ] Implement AST constructors in `src/ast.c` (`node_char`, `node_cat`, `node_alt`, `node_star`, …).
- [ ] Implement `ast_print()` — a debugging dump of the tree. **Do this before the matcher.**
- [ ] Implement the recursive-descent parser in `src/parse.c`.
- [ ] Implement `ast_free()`.
- [ ] Write parser tests: compile a pattern, print the tree, compare to an expected string.
- [ ] Commit: `Phase 4: parser and AST`.

### The grammar (memorize this)

```
regex       := alternation
alternation := concatenation ('|' concatenation)*
concatenation := repetition*
repetition  := atom ('*' | '+' | '?')*
atom        := '(' alternation ')'
             | '.'
             | '^'
             | '$'
             | '[' class ']'
             | '\' CHAR
             | CHAR
```

Precedence, from tightest to loosest: **quantifiers → concatenation → alternation**.

### Public API

```c
/* include/regex.h */
#ifndef REGEX_H
#define REGEX_H

typedef struct Regex Regex;   /* opaque */

/* Compile a pattern. Returns NULL on error; writes a message to errbuf. */
Regex *regex_compile(const char *pattern, char *errbuf, int errlen);

/* Free a compiled pattern. Safe to call with NULL. */
void regex_free(Regex *re);

/* Returns 1 if the pattern matches somewhere in `line`, else 0. */
int regex_search(const Regex *re, const char *line);

/* Optional: returns the end of the longest match starting at `text`, or NULL. */
const char *regex_match_at(const Regex *re, const char *text);

#endif
```

Why an opaque `Regex *`? It hides the AST from the CLI, so you can change the internals (e.g. swap in an NFA in Phase 8) without touching `sift.c`. This is a real software-engineering lesson.

### Parser design

The parser needs a **cursor**: a pointer into the pattern plus the original start (for error messages).

```c
typedef struct {
    const char *p;      /* current position        */
    const char *start;  /* pattern start           */
    char *err;          /* error buffer            */
    int   errlen;
    int   failed;
} Parser;
```

Recursive-descent functions mirror the grammar exactly:

```c
static Node *parse_alternation(Parser *ps);
static Node *parse_concatenation(Parser *ps);
static Node *parse_repetition(Parser *ps);
static Node *parse_atom(Parser *ps);
```

Sketches:

```c
static Node *parse_alternation(Parser *ps) {
    Node *left = parse_concatenation(ps);
    while (!ps->failed && *ps->p == '|') {
        ps->p++;
        Node *right = parse_concatenation(ps);
        left = node_alt(left, right);
    }
    return left;
}

static Node *parse_concatenation(Parser *ps) {
    Node *left = NULL;
    while (!ps->failed && *ps->p != '\0' &&
           *ps->p != '|' && *ps->p != ')') {
        Node *right = parse_repetition(ps);
        left = left ? node_cat(left, right) : right;
    }
    return left;   /* NULL means empty concatenation */
}

static Node *parse_repetition(Parser *ps) {
    Node *atom = parse_atom(ps);
    while (!ps->failed) {
        if (*ps->p == '*') { ps->p++; atom = node_star(atom); }
        else if (*ps->p == '+') { ps->p++; atom = node_plus(atom); }
        else if (*ps->p == '?') { ps->p++; atom = node_opt(atom); }
        else break;
    }
    return atom;
}

static Node *parse_atom(Parser *ps) {
    char c = *ps->p;
    switch (c) {
        case '(': {
            ps->p++;
            Node *inner = parse_alternation(ps);
            if (*ps->p != ')') { parser_error(ps, "missing ')'"); return NULL; }
            ps->p++;
            return inner;                 /* non-capturing group */
        }
        case '.': ps->p++; return node_any();
        case '^': ps->p++; return node_bol();
        case '$': ps->p++; return node_eol();
        case '[': return parse_class(ps);
        case '\\': return parse_escape(ps);
        case '\0': parser_error(ps, "unexpected end of pattern"); return NULL;
        default:  ps->p++; return node_char(c);
    }
}
```

Two details that make or break the parser:

1. **Empty concatenation must be allowed.** `a|` means "a or empty". `parse_concatenation` returning `NULL` is a valid empty node — but then `parse_alternation` must handle it, and `node_cat(NULL, x)` must mean `x`.
2. **Quantifier stacking.** `a**` is technically legal in many engines (meaning `(a*)*`). Accept it; the matcher's zero-width guard in Phase 5 prevents infinite loops.

### AST constructors and printer

```c
Node *node_char(char c);
Node *node_any(void);
Node *node_bol(void);
Node *node_eol(void);
Node *node_cat(Node *a, Node *b);   /* a or b may be NULL → returns the other */
Node *node_alt(Node *a, Node *b);   /* a or b may be NULL → returns the other */
Node *node_star(Node *a);
Node *node_plus(Node *a);           /* desugar: CAT(a, STAR(a))              */
Node *node_opt(Node *a);            /* desugar: ALT(a, empty)                */
Node *node_class(const char bits[256]);
void ast_free(Node *n);
void ast_print(const Node *n, int depth);
```

`ast_print` example output for `(ab|c)*`:

```
STAR
  ALT
    CAT
      CHAR a
      CHAR b
    CHAR c
```

If your parser produces this, it is correct. **Test the tree before you write the matcher.**

### Pitfalls

- **Precedence.** `ab|c` must parse as `(ab)|c`, not `a(b|c)`. The grammar above guarantees it.
- **Empty branches.** `a|`, `|a`, `()` are valid-ish; decide and test.
- **Memory leaks on parse error.** If `parse_atom` fails halfway, free what you built. A helper `parser_fail(ps, node)` helps.
- **Not advancing the cursor** → infinite loop. Every branch of `parse_atom` must consume at least one character or fail.
- **Recursion depth.** Deeply nested `((((...))))` can blow the stack. Add a depth counter (e.g. max 200) and error out. This is a real security consideration.

### Done when

- [ ] `regex_compile("(ab|c)*")` returns non-NULL.
- [ ] `ast_print` shows the correct tree for 10 different patterns.
- [ ] Malformed patterns (`(`, `[abc`, `a\`) return NULL and a clear error message.
- [ ] Every AST you build is freed (no leaks under your Phase 7 tools).
- [ ] All Appendix C Phase 4 cases pass.

---

## Phase 5 — Alternation, groups, and the full matcher

**Goal:** a matcher that walks the AST and returns every possible match end position, enabling correct greedy backtracking.

**You will learn:** backtracking, search over sets, leftmost-longest semantics, zero-width loop protection.

**Time:** 2–3 days.

### The design: return all end positions

The cleanest beginner-friendly matcher returns **a set of possible end positions** instead of a single answer.

```c
typedef struct PosSet {
    const char   *pos;
    struct PosSet *next;
} PosSet;

/* All positions where `n` can finish, matching starting at `text`. */
static PosSet *match_node(const Node *n, const char *text);
```

Helpers:

```c
static PosSet *ps_add(PosSet *set, const char *pos);   /* add if absent */
static int     ps_has(const PosSet *set, const char *pos);
static void    ps_free(PosSet *set);
```

Why a set? Because greedy matching is "try every possibility, then pick the longest." A set naturally represents *all* possibilities. **Deduplicating by pointer** also stops `(a*)*` from looping forever.

### Per-node rules

```c
/* N_CHAR */
if (*text == n->ch) return ps_add(NULL, text + 1);
return NULL;

/* N_ANY */
if (*text != '\0' && *text != '\n') return ps_add(NULL, text + 1);
return NULL;

/* N_BOL */
const char *start = re->text_start;   /* the whole subject start */
if (text == start || text[-1] == '\n') return ps_add(NULL, text);
return NULL;

/* N_EOL */
if (*text == '\0' || *text == '\n') return ps_add(NULL, text);
return NULL;

/* N_CLASS */
if (*text != '\0' && class_contains(n, (unsigned char)*text))
    return ps_add(NULL, text + 1);
return NULL;

/* N_ALT */
return ps_union(match_node(n->left, text), match_node(n->right, text));

/* N_CAT */
{
    PosSet *out = NULL;
    PosSet *a = match_node(n->left, text);
    for (PosSet *p = a; p; p = p->next) {
        PosSet *b = match_node(n->right, p->pos);
        for (PosSet *q = b; q; q = q->next)
            out = ps_add(out, q->pos);
        ps_free(b);
    }
    ps_free(a);
    return out;
}
```

`N_STAR` is the interesting one — compute the **reachable set** of positions:

```c
/* N_STAR: zero or more repetitions of child */
PosSet *reach  = ps_add(NULL, text);      /* zero reps: stay here   */
PosSet *front  = ps_add(NULL, text);      /* frontier to expand     */

while (front) {
    PosSet *nextfront = NULL;
    for (PosSet *p = front; p; p = p->next) {
        PosSet *ends = match_node(n->left, p->pos);
        for (PosSet *q = ends; q; q = q->next) {
            if (!ps_has(reach, q->pos)) {
                reach     = ps_add(reach, q->pos);
                nextfront = ps_add(nextfront, q->pos);
            }
        }
        ps_free(ends);
    }
    ps_free(front);
    front = nextfront;
}
return reach;   /* includes the zero-repetition position */
```

> **The zero-width guard:** `ps_has(reach, ...)` ensures a position is only expanded once. If the child can match the empty string (e.g. `(a*)*`), the frontier eventually becomes empty and the loop stops. Without this, you get an infinite loop. This single detail is what most homemade engines get wrong.

`N_PLUS` and `N_OPT` can be desugared in the parser (`a+` → `CAT(a, STAR(a))`, `a?` → `ALT(a, empty)`), or handled with rules analogous to `N_STAR`/`N_ALT`. Desugaring is simpler; do that.

### Top-level search (leftmost-longest)

```c
const char *regex_match_at(const Regex *re, const char *text) {
    if (re->root->type == N_BOL)
        return match_and_pick_longest(re->root, text, re);
    for (const char *start = text; ; start++) {
        PosSet *ends = match_node(re->root, start);
        if (ends) {
            const char *best = pick_longest(ends);
            ps_free(ends);
            return best;
        }
        if (*start == '\0') break;
    }
    return NULL;
}
```

- **Leftmost:** the loop tries the earliest starting position first.
- **Longest:** among all end positions, pick the farthest one.
- That combination is called **leftmost-longest**, the classic POSIX rule.

For line-based searching (`regex_search`), run `regex_match_at` on each line. For `-o`, use the returned end position to slice the match.

### Tasks

- [ ] Implement `PosSet` helpers (add, has, free, union).
- [ ] Implement `match_node` for every node type.
- [ ] Implement `regex_match_at` and `regex_search`.
- [ ] Add `-o` (only matching text) support in a scratch `main` so you can see the matched substring.
- [ ] Test all Appendix C Phase 5 cases, especially `(ab|cd)*e`.
- [ ] Commit: `Phase 5: AST matcher with alternation and groups`.

### Pitfalls

- **Greedy vs. lazy.** This engine is greedy. `a*` returns the longest. Do not try to implement `a*?` yet.
- **Anchors in the wrong place.** `^` inside `(^a|b)` still means "start of line." Anchors are zero-width position checks.
- **Forgetting to free `PosSet`s.** This is the #1 leak source. Each `match_node` call returns an owned list; every caller frees it.
- **Matching an empty pattern.** `regex_compile("")` should produce a node that matches everything; make sure the parser allows it.
- **Performance.** `match_node` may revisit positions. That is acceptable for v1. Note it in the README; Phase 8 fixes it.

### Done when

- [ ] `sift "(ab|cd)*e" "abcdabe"` matches.
- [ ] `sift "a|b|c" "zzb"` matches.
- [ ] `sift -o "[0-9]+" "abc123def456"` prints `123` (and `456` once `-o` loops).
- [ ] `sift "^(foo|bar)$" "foo"` matches; `"xfoo"` does not.
- [ ] `(a*)*` does **not** hang on any input.
- [ ] All Appendix C Phase 5 cases pass.

---

# Category D — The product (CLI)

## Phase 6 — The `sift` command-line tool

**Goal:** turn the library into a real, useful CLI.

**You will learn:** argument parsing, file I/O, line reading, ANSI color, error handling, exit codes.

**Time:** 1–2 days.

### CLI specification

```
Usage: sift [OPTIONS] PATTERN [FILE...]

  -i            case-insensitive match
  -v            invert match (print non-matching lines)
  -c            print only a count of matching lines
  -n            prefix line numbers
  -l            print only names of files with matches
  -o            print only the matched text, one per line
  -r            recurse into directories
  -h            show help
  --color=WHEN  always | auto | never   (default: auto)

Exit status: 0 = lines selected, 1 = none, 2 = error.
```

### Tasks

- [ ] Parse `argv` manually (no `getopt`, for portability and learning).
- [ ] Implement `read_line(FILE *)` that returns a `malloc`'d line (without `\n`), or `NULL` at EOF.
- [ ] Compile the pattern once; reuse it for every line.
- [ ] Implement each flag, one at a time, testing after each.
- [ ] Implement color highlighting for `--color=always`.
- [ ] Implement `-r` with `<dirent.h>` (MinGW provides it). Skip `.` and `..`.
- [ ] Handle `-` as stdin.
- [ ] Return the correct exit code.
- [ ] Commit: `Phase 6: sift CLI`.

### Line reader (portable, no `getline`)

```c
/* Returns a malloc'd line WITHOUT trailing newline. Caller frees. */
char *read_line(FILE *f) {
    size_t cap = 128, len = 0;
    char *buf = malloc(cap);
    if (!buf) return NULL;
    int c;
    while ((c = fgetc(f)) != EOF && c != '\n') {
        if (len + 1 >= cap) {
            cap *= 2;
            char *nb = realloc(buf, cap);
            if (!nb) { free(buf); return NULL; }
            buf = nb;
        }
        buf[len++] = (char)c;
    }
    if (c == EOF && len == 0) { free(buf); return NULL; }  /* true EOF */
    buf[len] = '\0';
    return buf;
}
```

`getline` is POSIX and **not** standard C; MinGW may not expose it. The version above works everywhere.

### Color output

ANSI escape codes are just bytes in the string:

```c
#define COLOR_RED   "\033[1;31m"
#define COLOR_RESET "\033[0m"

printf("%s%s%s\n", COLOR_RED, matched_text, COLOR_RESET);
```

On Windows, enable virtual-terminal processing once at startup:

```c
#ifdef _WIN32
#include <windows.h>
static void enable_ansi(void) {
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (GetConsoleMode(h, &mode))
        SetConsoleMode(h, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
}
#endif
```

Otherwise Windows may print raw `←[1;31m`. If VT mode is unavailable, fall back to no color.

### Recursive directory walk

```c
#include <dirent.h>

static void walk(const char *path, const Regex *re, Flags *fl) {
    DIR *d = opendir(path);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        char full[4096];
        snprintf(full, sizeof full, "%s/%s", path, e->d_name);
        /* stat() to decide file vs directory; recurse or search */
    }
    closedir(d);
}
```

Use `stat()` from `<sys/stat.h>` to distinguish files from directories. Guard against path longer than the buffer.

### Pitfalls

- **Recompiling the pattern per line** — compile once. This is both correctness (error handling) and speed.
- **`fgets` truncation** — long lines get split, producing false negatives. Use the growing reader above.
- **CRLF files** — strip a trailing `\r` after reading a line, or `$` will never match on Windows files.
- **`-v` + `-o`** — nonsensical together; print an error or define behavior.
- **Color + `-v`** — invert prints the whole line unhighlighted; define it.
- **Binary files** — refuse or document. Don't crash on `'\0'` bytes; treat each chunk as a line or skip.
- **Exit code** — return 0 only if at least one line/file matched (unless `-v`).

### Done when

- [ ] `sift "foo" tests/fixtures/sample.txt` prints matching lines.
- [ ] `-i`, `-v`, `-c`, `-n`, `-l`, `-o`, `-r` all work.
- [ ] `sift --color=always "foo" file` highlights the match.
- [ ] Nonexistent file → error message on stderr, exit 2.
- [ ] `sift "zzz" file` → exit 1, no output.
- [ ] All Appendix C Phase 6 cases pass.

---

# Category E — Quality and hardening

## Phase 7 — Testing, fuzzing, and memory safety

**Goal:** prove the engine is correct and leak-free.

**You will learn:** table-driven tests, differential testing, fuzzing, sanitizers.

**Time:** 1–2 days.

### Tasks

- [ ] Build a tiny test harness (no external framework).
- [ ] Convert every Appendix C case into a table-driven test.
- [ ] Add differential testing against Python's `re`.
- [ ] Add a parser fuzzer: random bytes must never crash.
- [ ] Run under ASan/UBSan (or valgrind in WSL) and fix every issue.
- [ ] Add `make test` and `make asan` targets.
- [ ] Commit: `Phase 7: tests, fuzzing, sanitizers`.

### Test harness

```c
static int failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        failures++; \
    } \
} while (0)

typedef struct {
    const char *pattern;
    const char *text;
    int         expected;   /* 1 = match, 0 = no match */
} Case;

static void run_cases(const Case *cases, size_t n) {
    for (size_t i = 0; i < n; i++) {
        char err[256];
        Regex *re = regex_compile(cases[i].pattern, err, sizeof err);
        if (!re) {
            printf("FAIL compile %s: %s\n", cases[i].pattern, err);
            failures++;
            continue;
        }
        int got = regex_search(re, cases[i].text);
        if (got != cases[i].expected) {
            printf("FAIL: /%s/ on \"%s\" expected %d got %d\n",
                   cases[i].pattern, cases[i].text,
                   cases[i].expected, got);
            failures++;
        }
        regex_free(re);
    }
}

int main(void) {
    /* ... call run_cases with each phase's table ... */
    printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
    return failures ? 1 : 0;
}
```

### Differential testing (the secret weapon)

Write a Python script that generates random patterns and texts, computes the truth with `re`, and compares:

```python
# tests/diff_test.py  (run: python tests/diff_test.py)
import random, subprocess, re, sys

alphabet = "ab*|()[]^$."
def rand_pat(n):
    return "".join(random.choice(alphabet) for _ in range(n))

random.seed(1)
bad = 0
for _ in range(2000):
    pat = rand_pat(random.randint(1, 8))
    txt = "".join(random.choice("ab") for _ in range(8))
    try:
        expected = 1 if re.search(pat, txt) else 0
    except re.error:
        continue                     # skip patterns Python rejects
    out = subprocess.run(["./sift", pat, "-"], input=txt.encode(),
                         capture_output=True).returncode
    got = 0 if out == 1 else 1
    if got != expected:
        bad += 1
        print(f"MISMATCH /{pat}/ on {txt!r}: py={expected} us={got}")
print("mismatches:", bad)
sys.exit(1 if bad else 0)
```

> Some mismatches are legitimate: your supported syntax differs from Python's. Whitelist the differences in the script, or restrict the random alphabet to syntax both support. The **process** of investigating a mismatch is where the learning happens.

### Fuzzer

```c
/* tests/fuzz_parse.c — random bytes into the parser; it must never crash */
for (int i = 0; i < 100000; i++) {
    char buf[64];
    int n = rand() % (sizeof buf - 1);
    for (int j = 0; j < n; j++) buf[j] = (char)(rand() & 0xFF);
    buf[n] = '\0';
    char err[256];
    Regex *re = regex_compile(buf, err, sizeof err);
    regex_free(re);                 /* NULL is fine */
}
puts("fuzz done");
```

Run the fuzzer **under ASan**. Any crash is a real bug (usually an out-of-bounds read in the class parser).

### Pitfalls

- **Testing only happy paths** — the bugs live in `[`, `(`, `\`, and empty branches.
- **Leaking in tests** — failures are hidden if you don't free. ASan's leak checker catches this.
- **Ignoring warnings** — build the test target with the same flags as the app.
- **A test that can't fail** — always confirm a test fails when you intentionally break the code.

### Done when

- [ ] `make test` prints `OK` with 0 failures.
- [ ] Differential test runs 2000 cases with no unexplained mismatches.
- [ ] Fuzzer runs 100k random patterns without crashing.
- [ ] ASan/valgrind reports **zero** leaks and **zero** invalid accesses on the full test suite.
- [ ] All Appendix C cases pass.

---

# Category F — Advanced / stretch

## Phase 8 — Thompson NFA (linear-time engine)

**Goal:** replace the backtracking matcher with an NFA simulation that runs in O(pattern × text).

**Do this only if you have spare days.** It is a "wow" differentiator but not required.

**You will learn:** Thompson construction, epsilon transitions, NFA simulation, the theory connection.

**Time:** 2–3 days (or skip).

### The idea

1. **Compile the AST into NFA states.** Each state has a type (`CHAR`, `SPLIT`, `MATCH`) and up to two outgoing arrows. `SPLIT` is an epsilon transition: "be in both states at once."
2. **Simulate a set of states.** Start with the epsilon-closure of the start state. For each character, advance every active `CHAR` state that matches, then take the epsilon-closure again. If `MATCH` is ever in the set, the pattern matches.

```
CHAR c   ──c──▶ next
SPLIT    ──▶ a
         └─▶ b
MATCH    (accept)
```

Thompson construction, rule by rule:

| AST node | NFA fragment |
|---|---|
| `CHAR c` | `[c] → out` |
| `CAT(a,b)` | connect `a.out` → `b.in` |
| `ALT(a,b)` | `SPLIT → a.in`, `SPLIT → b.in`; both outs → common out |
| `STAR(a)` | `SPLIT → a.in`, `SPLIT → out`; `a.out → SPLIT` |

Simulation sketch:

```c
typedef struct State {
    int type;             /* CHAR, SPLIT, MATCH */
    char ch;
    struct State *out1, *out2;
} State;

typedef struct { State **v; int n, cap; } StateList;

static void addstate(StateList *l, State *s);   /* epsilon closure, visited flag */
```

This is a bigger rewrite. Keep the AST; only replace `match_ast.c` with `nfa.c` and switch the `Regex` struct's internal pointer. The CLI and parser stay unchanged — that is the payoff of the opaque API.

### Done when

- [ ] The full Appendix C suite passes with the NFA engine.
- [ ] A pathological pattern (`(a+)+$` on `aaaa…b`) finishes quickly instead of hanging.
- [ ] You can explain the difference between backtracking and NFA simulation in one paragraph.

> If you skip Phase 8, write a short "Future work" note in the README explaining the tradeoff. That still earns credit for understanding.

---

# Category G — Delivery

## Phase 9 — Polish, docs, and demo

**Goal:** make the project easy to build, understand, and grade.

**Time:** 1–2 days.

### Tasks

- [ ] Write `README.md` (template below).
- [ ] Add a demo script or animated GIF/screenshot.
- [ ] Add `make` targets: `all`, `test`, `asan`, `clean`.
- [ ] Run a final clean build from scratch (`make clean && make`).
- [ ] Check out the repo into a fresh folder and build there (catches missing files).
- [ ] Record a 2-minute demo or prepare a live demo.
- [ ] Commit and push: `Phase 9: docs and release`.

### README template

```markdown
# sift — a regex engine and grep clone in C

A regular-expression engine written from scratch in C11, with a grep-like CLI.
No external libraries.

## Build
    make            # or: build.bat
    ./sift --help

## Usage
    sift [OPTIONS] PATTERN [FILE...]

## Supported syntax
(table from Section 7.1)

## Design
- `parse.c` — recursive-descent parser (EBNF → AST)
- `match_ast.c` — backtracking matcher over the AST (leftmost-longest)
- `sift.c` — CLI, file walking, ANSI color

## Testing
    make test
    make asan
    python tests/diff_test.py

## Limitations
- No backreferences or lookaround (not regular).
- Backtracking engine; worst-case exponential. See Future work.
- Byte-oriented; no UTF-8 classes.

## What I learned
(3–5 honest sentences — graders love this section)
```

### Demo checklist

- [ ] A pattern with `*`, `+`, `.`, a class, and `|` in one command.
- [ ] `-i -r` across a folder.
- [ ] `-o` extracting emails or numbers.
- [ ] A malformed pattern producing a clean error.
- [ ] Show `make test` passing.

### Done when

- [ ] A stranger can clone, build, and run it using only the README.
- [ ] The demo takes under 3 minutes.
- [ ] `make clean && make && make test` succeeds from scratch.
- [ ] The README limitations section is honest.

---

## 16. 14-day schedule

| Day | Phase | Deliverable |
|---|---|---|
| 1 | 0 | Toolchain, repo, Makefile, first commit |
| 2 | 1 | Literals, `.`, `*`, `^`, `$` working |
| 3 | 1 | Trace exercises + tests, commit |
| 4 | 2 | `+`, `?`, escapes |
| 5 | 3 | Character classes |
| 6 | 4 | AST types + constructors + `ast_print` |
| 7 | 4 | Recursive-descent parser + tests |
| 8 | 4 | Error handling, memory cleanup, commit |
| 9 | 5 | `PosSet`, `match_node` (CHAR/ANY/CAT/ALT) |
| 10 | 5 | `STAR` with zero-width guard, top-level search |
| 11 | 6 | CLI flags, line reader, exit codes |
| 12 | 6 | Color, recursive walk, `-o` |
| 13 | 7 | Test tables, differential test, fuzzer |
| 14 | 7 | Sanitizers, fix leaks, commit |
| 15 | 9 | README, demo, final clean build |
| 16 | buffer / 8 | Stretch (NFA) or presentation prep |

If a phase slips, **compress Phase 2 and 3 into one day** (they are warm-up) and protect Phase 7. Tests and docs are what separate a B from an A.

---

## 17. Golden rules for a first-timer

1. **Compile every day.** A repo that doesn't build is a repo in crisis.
2. **One phase, one commit.** Write clear messages (`Phase 4: parser handles alternation`).
3. **Test the smallest thing.** Implement `class_match`, test it in a `main`, *then* wire it in.
4. **Read the compiler.** `-Wall -Wextra -Wpedantic` are your free code review.
5. **Draw memory.** When a pointer confuses you, draw boxes and arrows on paper.
6. **Explain it out loud.** If you can explain `matchstar` to a friend, you own it.
7. **Keep a bug log.** One line per bug: symptom → cause → fix. This becomes your README's "What I learned".
8. **Timebox research.** 20 minutes stuck → ask, or write a tiny experiment.
9. **Cut features, not correctness.** A small correct engine beats a big broken one.
10. **Push to GitHub.** Your laptop is not a backup.

---

## 18. Common beginner mistakes

**C mistakes**

- Using `=` instead of `==` in conditions.
- Reading uninitialized memory (`Node *n; n->type = ...`).
- Forgetting `'\0'` when building strings.
- `sizeof(pointer)` instead of `sizeof(struct)` in `malloc`.
- Freeing a pointer twice, or using it after `free`.
- Signed `char` vs `unsigned char` for bytes ≥ 128.
- Off-by-one when allocating (`malloc(len)` instead of `malloc(len + 1)`).

**Regex-specific mistakes**

- Treating `$` as a normal character instead of an anchor.
- Forgetting the zero-repetition case in `*`.
- Infinite loop on `(a*)*` / zero-width matches.
- Wrong precedence (`ab|c` vs `a(b|c)`).
- Not handling an unclosed `[` or `(`.
- Recompiling the pattern for every line.
- Assuming `.` matches newline.
- Reusing a `PosSet` after freeing it.

**Project mistakes**

- Building the CLI before the engine works.
- Skipping tests "for now" and never returning.
- No `.gitignore` → committing `.exe` files.
- Waiting until the last day to write the README.

---

## 19. When you get stuck

1. **Reduce the input.** If `(ab|cd)*e` fails, try `ab`, then `ab|cd`, then `(ab|cd)`, then add `*`.
2. **Print the AST.** `ast_print` answers most parser questions instantly.
3. **Print the `PosSet`.** Add a debug function that prints every end position; compare with your hand trace.
4. **Use gdb.** `break match_node`, `run`, `bt`, `print *n`, `print text`. (Appendix D.)
5. **Write the failing case as a test first.** Then fix until it turns green.
6. **Explain the trace on paper.** The algorithm is small; the bug is usually one wrong pointer advance.
7. **Ask a focused question.** Include: expected, actual, the smallest failing input, and what you already tried.

---

## 20. Definition of done / self-grading rubric

| Area | Weight | What "full marks" looks like |
|---|---|---|
| Core correctness | 30% | All v1 syntax works; Appendix C passes |
| Design & code quality | 20% | Clear modules, comments where needed, no global spaghetti |
| Tests | 20% | Table tests + differential + fuzzer, all passing |
| Memory safety | 10% | Zero leaks/invalid accesses under ASan or valgrind |
| CLI usability | 10% | Flags work, errors are clear, exit codes correct |
| Docs & demo | 10% | README builds from scratch; 2-minute demo |

Stretch (extra credit): Phase 8 NFA, `{n,m}` repetition, `-A/-B` context lines, benchmark table.

---

## Appendix A — Grammar reference

```
regex       := alternation
alternation := concatenation ('|' concatenation)*
concatenation := repetition*
repetition  := atom ('*' | '+' | '?')*
atom        := '(' alternation ')'
             | '.'
             | '^'
             | '$'
             | '[' '^'? class_item+ ']'
             | '\' CHAR
             | CHAR

class_item  := CHAR '-' CHAR       (range)
             | CHAR                (single)
```

Operator precedence (tightest first):

1. Quantifiers `*` `+` `?`
2. Concatenation (juxtaposition)
3. Alternation `|`

---

## Appendix B — Makefile and build fallback

### Makefile

```make
CC       := gcc
CFLAGS   := -std=c11 -Wall -Wextra -Wpedantic -g -O0 -Iinclude
TARGET   := sift
SRC      := $(wildcard src/*.c)
OBJ      := $(SRC:.c=.o)

TEST_SRC := tests/test_regex.c $(filter-out src/sift.c,$(SRC))
TEST_BIN := tests/test_regex

.PHONY: all clean test asan run

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

test: $(TEST_BIN)
	./$(TEST_BIN)

$(TEST_BIN): $(TEST_SRC) include/regex.h
	$(CC) $(CFLAGS) -o $@ $(TEST_SRC)

asan: CFLAGS += -fsanitize=address,undefined -fno-omit-frame-pointer
asan: clean all test

run: all
	./$(TARGET) "a*b" tests/fixtures/sample.txt

clean:
	rm -f $(OBJ) $(TARGET) $(TEST_BIN)
```

> On Windows with MSYS2's `make`, `rm` and `./` work. If you use `mingw32-make` from cmd, change `rm -f` to `del /Q` and `./` to `.\\`.

### `build.bat` fallback (no make)

```bat
@echo off
set CFLAGS=-std=c11 -Wall -Wextra -Wpedantic -g -O0 -Iinclude
gcc %CFLAGS% src\sift.c src\matcher.c src\parse.c src\ast.c src\match_ast.c -o sift.exe
if errorlevel 1 exit /b 1
echo Built sift.exe
```

Adjust the file list as you add files.

---

## Appendix C — Test cases by phase

Format: `pattern | text | expected (1 = match)`.

### Phase 1

| Pattern | Text | Exp |
|---|---|---|
| `abc` | `abc` | 1 |
| `abc` | `xabcx` | 1 |
| `abc` | `ab` | 0 |
| `^abc` | `abc` | 1 |
| `^abc` | `xabc` | 0 |
| `abc$` | `xabc` | 1 |
| `abc$` | `abcx` | 0 |
| `a.c` | `abc` | 1 |
| `a.c` | `ac` | 0 |
| `a*` | `` | 1 |
| `a*` | `aaa` | 1 |
| `a*b` | `aaab` | 1 |
| `a*b` | `b` | 1 |
| `a*b` | `ac` | 0 |
| `` | `anything` | 1 |

### Phase 2

| Pattern | Text | Exp |
|---|---|---|
| `ab+c` | `abbc` | 1 |
| `ab+c` | `ac` | 0 |
| `ab?c` | `ac` | 1 |
| `ab?c` | `abc` | 1 |
| `ab?c` | `abbc` | 0 |
| `colou?r` | `color` | 1 |
| `colou?r` | `colour` | 1 |
| `a\.b` | `a.b` | 1 |
| `a\.b` | `axb` | 0 |
| `\\` | `\` | 1 |

### Phase 3

| Pattern | Text | Exp |
|---|---|---|
| `[abc]` | `b` | 1 |
| `[abc]` | `d` | 0 |
| `[^abc]` | `d` | 1 |
| `[^abc]` | `a` | 0 |
| `[a-c]` | `b` | 1 |
| `[a-c]` | `d` | 0 |
| `[]a]` | `]` | 1 |
| `[-a]` | `-` | 1 |
| `[a-]` | `-` | 1 |
| `[0-9]+` | `abc123` | 1 |
| `[a-c]+x` | `abcx` | 1 |

### Phase 4 (parser — inspect `ast_print`, not just match)

| Pattern | Tree shape |
|---|---|
| `ab` | `CAT / CHAR a / CHAR b` |
| `ab|c` | `ALT / CAT(a,b) / CHAR c` |
| `a(b|c)d` | `CAT(a, CAT(ALT(b,c), d))` |
| `(ab)*` | `STAR / CAT(a,b)` |
| `[a-z]+` | `PLUS / CLASS` |
| `^a$` | `CAT(BOL, CAT(a, EOL))` |
| `(` | error: missing `)` |
| `[abc` | error: missing `]` |
| `a\` | error: trailing backslash |

### Phase 5

| Pattern | Text | Exp |
|---|---|---|
| `a|b` | `b` | 1 |
| `cat|dog` | `hotdog` | 1 |
| `(ab)+` | `ababab` | 1 |
| `(ab)+` | `aba` | 1 |
| `(ab|cd)*e` | `abcdabe` | 1 |
| `^(foo|bar)$` | `foo` | 1 |
| `^(foo|bar)$` | `xfoo` | 0 |
| `(a*)*` | `aaa` | 1 (must not hang) |
| `(a*)*b` | `aaab` | 1 |
| `a+` | `aaa` | 1 |
| `a+` | `` | 0 |
| `(a|b)*c` | `ababc` | 1 |

`-o` extraction tests:

| Pattern | Text | Extracted |
|---|---|---|
| `[0-9]+` | `abc123def` | `123` |
| `[a-z]+@[a-z]+` | `mail me: a@b ok` | `a@b` |
| `\d\d` | `x42y` | `42` |

### Phase 6 (CLI)

| Command | Expectation |
|---|---|
| `sift foo sample.txt` | matching lines only |
| `sift -n foo sample.txt` | matching lines with `N:` prefix |
| `sift -c foo sample.txt` | one number |
| `sift -v foo sample.txt` | non-matching lines |
| `sift -i FOO sample.txt` | matches `foo` |
| `sift -o "[0-9]+" sample.txt` | numbers only |
| `sift -l foo .` | file names |
| `sift "foo" missing.txt` | error, exit 2 |
| `sift "zzz" sample.txt` | exit 1 |

---

## Appendix D — Debugging with gdb

```text
gcc -std=c11 -g -O0 -Iinclude src/*.c -o sift.exe
gdb ./sift.exe

(gdb) break match_node          # stop on entry
(gdb) run "a*b" "aaab"
(gdb) bt                        # backtrace: how did we get here?
(gdb) print *n                  # inspect the current node
(gdb) print text                # print the pointer
(gdb) print *text               # print the current character
(gdb) next                      # step over
(gdb) step                      # step into
(gdb) continue                  # resume
(gdb) info locals               # all local variables
```

Useful tricks:

- `set print pretty on` — pretty-prints structs.
- `frame 2` — jump to a specific stack frame.
- `watch x` — stop when a variable changes.
- `finish` — run until the current function returns.

When a crash happens: run under gdb, reproduce, and type `bt`. The top frame is where it crashed; the frame below is who called it with bad data.

---

## Appendix E — Memory ownership checklist

Before you commit each phase, answer these:

- [ ] Every `malloc`/`calloc`/`realloc` result is checked for `NULL`.
- [ ] Every allocated object has exactly one owner.
- [ ] Every owner has a `*_free` function.
- [ ] `regex_free(NULL)` is safe.
- [ ] `ast_free` frees children **before** the parent.
- [ ] Parse errors free everything built so far.
- [ ] `PosSet` lists returned by `match_node` are freed by the caller.
- [ ] No pointer is used after `free`.
- [ ] `read_line`'s result is freed by the caller.
- [ ] Strings have room for `'\0'`.

Run this after each phase:

```powershell
gcc -std=c11 -Wall -Wextra -g -fsanitize=address,undefined -Iinclude src\*.c tests\test_regex.c -o test.exe
.\test.exe
```

If ASan is unavailable on your MinGW, run the same code in WSL:

```bash
sudo apt install valgrind
valgrind --leak-check=full ./test_regex
```

---

## Appendix F — Glossary

| Term | Meaning |
|---|---|
| **Atom** | The smallest unit a quantifier applies to: a char, `.`, a class, or a group |
| **Alternation** | `a|b` — match either side |
| **Anchor** | Zero-width assertion about position: `^`, `$` |
| **AST** | Abstract Syntax Tree — the parsed structure of a pattern |
| **Backtracking** | Trying one path, then undoing and trying another |
| **Character class** | `[abc]`, `[^0-9]` — a set of allowed characters |
| **Concatenation** | Matching one thing immediately followed by another |
| **DFA** | Deterministic Finite Automaton — one transition per state/char |
| **EBNF** | Extended Backus–Naur Form — notation for grammars |
| **Epsilon transition** | A state change that consumes no input |
| **Greedy** | Matching as much as possible (`a*` prefers more `a`s) |
| **Leftmost-longest** | Start at the earliest position; take the longest match there |
| **NFA** | Nondeterministic Finite Automaton — can be in several states at once |
| **Node** | One element of an AST |
| **Opaque type** | A struct whose definition is hidden from users of the header |
| **Quantifier** | `*`, `+`, `?`, `{n,m}` — how many times to repeat |
| **Recursive descent** | A parser where each grammar rule is a function |
| **Sanitizer** | A compiler tool that detects memory/UB errors at runtime |
| **Tombstone** | A marker for a deleted slot (relevant to hash tables, not regex) |
| **Zero-width** | Matching without consuming input (anchors, empty matches) |

---

## Appendix G — Resources

**Reading**

- Russ Cox, *Regular Expression Matching Can Be Simple And Fast* — the canonical explanation of NFA-based matching.
- Kernighan & Pike, *The Practice of Programming*, chapter 9 — the 30-line matcher.
- *Compilers: Principles, Techniques, and Tools* (the "dragon book"), the lexing/parsing chapters — for the formal view.
- Your Theory course notes on regular languages, NFA→DFA subset construction, and the pumping lemma.

**Comparisons and testing**

- `grep -E` and Python's `re` — use them as oracles in differential tests.
- `man 3 regex` — the POSIX regex API, to see how a real library is shaped.

**Inspiration (don't copy; learn structure)**

- `mrparsing/C-Projects` — "Tiny Regex/Grep" reference, rated 3/5 difficulty.
- `codecrafters-io/build-your-own-x` — broader "build your own X" ideas.
- `practical-tutorials/project-based-learning` — C/C++ tutorial index.

**Tooling**

- `gcc`, `gdb`, `make` — already installed or one command away.
- AddressSanitizer / UBSan or valgrind — memory safety.
- Python 3 — differential testing.

---

## Final note

You do not need to be a C expert to finish this. You need to **keep the program compiling**, **test one small thing at a time**, and **follow the phases in order**.

If you only reach Phase 3, you will have a real regex engine. If you reach Phase 6, you will have a tool you can actually use. If you reach Phase 9, you will have a project that looks like it was built by someone with far more experience — because the process, not the language, is what makes it good.

Start with Phase 0. Good luck.
