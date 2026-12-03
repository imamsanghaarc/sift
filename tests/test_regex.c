/* Table-driven tests. Grows as phases are added. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "regex.h"

static int failures = 0;

typedef struct {
    const char *pattern;
    const char *text;
    int         expected;   /* 1 = match, 0 = no match */
} Case;

typedef struct {
    const char *pattern;
    int         expected;   /* 1 = valid, 0 = malformed */
} ValidCase;

typedef struct {
    const char *pattern;
    const char *tree;
} TreeCase;

typedef struct {
    const char *pattern;
} BadPattern;

static void run_cases(const Case *cases, size_t n, const char *phase)
{
    size_t i;

    for (i = 0; i < n; i++) {
        int got = regex_match(cases[i].pattern, cases[i].text);
        if (got != cases[i].expected) {
            printf("FAIL [%s]: /%s/ on \"%s\" expected %d, got %d\n",
                   phase, cases[i].pattern, cases[i].text,
                   cases[i].expected, got);
            failures++;
        }
    }
}

static void run_valid_cases(const ValidCase *cases, size_t n, const char *phase)
{
    size_t i;

    for (i = 0; i < n; i++) {
        char err[256];
        int got = regex_check(cases[i].pattern, err, sizeof err);

        if (got != cases[i].expected) {
            printf("FAIL [%s]: validate /%s/ expected %d, got %d (%s)\n",
                   phase, cases[i].pattern, cases[i].expected, got, err);
            failures++;
        }
    }
}

static void run_tree_cases(const TreeCase *cases, size_t n, const char *phase)
{
    size_t i;

    for (i = 0; i < n; i++) {
        char  err[256];
        Regex *re = regex_compile(cases[i].pattern, err, sizeof err);

        if (re == NULL) {
            printf("FAIL [%s]: compile /%s/ failed: %s\n",
                   phase, cases[i].pattern, err);
            failures++;
            continue;
        }

        {
            char *got = ast_to_string(regex_root(re));

            if (got == NULL || strcmp(got, cases[i].tree) != 0) {
                printf("FAIL [%s]: tree for /%s/\n"
                       "--- expected ---\n%s--- got ---\n%s\n",
                       phase, cases[i].pattern, cases[i].tree,
                       got != NULL ? got : "(null)");
                failures++;
            }
            free(got);
        }

        regex_free(re);
    }
}

static void run_bad_patterns(const BadPattern *cases, size_t n,
                             const char *phase)
{
    size_t i;

    for (i = 0; i < n; i++) {
        char  err[256];
        Regex *re;

        err[0] = '\0';
        re = regex_compile(cases[i].pattern, err, sizeof err);

        if (re != NULL) {
            printf("FAIL [%s]: /%s/ was accepted but should be rejected\n",
                   phase, cases[i].pattern);
            failures++;
            regex_free(re);
        } else if (err[0] == '\0') {
            printf("FAIL [%s]: /%s/ rejected with an empty message\n",
                   phase, cases[i].pattern);
            failures++;
        }
    }
}

static void run_depth_tests(void)
{
    char  pattern[602];
    int   i;
    int   d = 0;
    char  err[256];
    Regex *re;

    /* 100 levels: must succeed. */
    for (i = 0; i < 100; i++) pattern[d++] = '(';
    pattern[d++] = 'a';
    for (i = 0; i < 100; i++) pattern[d++] = ')';
    pattern[d] = '\0';

    re = regex_compile(pattern, err, sizeof err);
    if (re == NULL) {
        printf("FAIL [Phase 4 depth]: 100 levels rejected: %s\n", err);
        failures++;
    } else {
        regex_free(re);
    }

    /* 250 levels: over MAX_DEPTH, must be rejected cleanly. */
    d = 0;
    for (i = 0; i < 250; i++) pattern[d++] = '(';
    pattern[d++] = 'a';
    for (i = 0; i < 250; i++) pattern[d++] = ')';
    pattern[d] = '\0';

    re = regex_compile(pattern, err, sizeof err);
    if (re != NULL) {
        printf("FAIL [Phase 4 depth]: 250 levels was accepted\n");
        failures++;
        regex_free(re);
    } else if (strstr(err, "deep") == NULL) {
        printf("FAIL [Phase 4 depth]: wrong message: %s\n", err);
        failures++;
    }
}

int main(void)
{
    static const Case phase1[] = {
        { "abc",   "abc",      1 },
        { "abc",   "xabcx",    1 },
        { "abc",   "ab",       0 },
        { "^abc",  "abc",      1 },
        { "^abc",  "xabc",     0 },
        { "abc$",  "xabc",     1 },
        { "abc$",  "abcx",     0 },
        { "a.c",   "abc",      1 },
        { "a.c",   "ac",       0 },
        { "a*",    "",         1 },
        { "a*",    "aaa",      1 },
        { "a*b",   "aaab",     1 },
        { "a*b",   "b",        1 },
        { "a*b",   "ac",       0 },
        { "",      "anything", 1 },
    };

    static const Case phase2[] = {
        /* + */
        { "^ab+c$",  "abbc",   1 },
        { "^ab+c$",  "abbbc",  1 },
        { "^ab+c$",  "ac",     0 },
        { "a+",      "aaa",    1 },
        { "a+",      "",       0 },
        { "a+",      "bbb",    0 },
        /* ? */
        { "ab?c",    "ac",     1 },
        { "ab?c",    "abc",    1 },
        { "ab?c",    "abbc",   0 },
        { "colou?r", "color",  1 },
        { "colou?r", "colour", 1 },
        { "^a?b$",   "b",      1 },
        { "^a?b$",   "ab",     1 },
        { "^a?b$",   "aab",    0 },
        /* escapes */
        { "a\\.b",   "a.b",    1 },
        { "a\\.b",   "axb",    0 },
        { "\\\\",    "\\",     1 },
        { "^a\\.+b$", "a...b", 1 },
        { "^a\\.+b$", "axxb",  0 },
        { "^\\*+$",  "***",    1 },
        { "^a\\?b$", "a?b",    1 },
    };

    static const Case phase3[] = {
        /* basic classes */
        { "[abc]",     "b",       1 },
        { "[abc]",     "d",       0 },
        { "[^abc]",    "d",       1 },
        { "[^abc]",    "a",       0 },
        { "[a-c]",     "b",       1 },
        { "[a-c]",     "d",       0 },
        { "[]a]",      "]",       1 },
        { "[-a]",      "-",       1 },
        { "[a-]",      "-",       1 },
        { "[0-9]+",    "abc123",  1 },
        { "[a-c]+x",   "abcx",    1 },

        /* anchored whole-string checks */
        { "^[0-9]+$",  "12345",   1 },
        { "^[0-9]+$",  "123a",    0 },
        { "^[0-9]+$",  "",        0 },
        { "^[^0-9]+$", "abc",     1 },
        { "^[^0-9]+$", "abc1",    0 },
        { "^[A-Z][a-z]+$", "Hello", 1 },
        { "^[A-Z][a-z]+$", "hello", 0 },
        { "^[a-zA-Z_][a-zA-Z0-9_]*$", "hello_42", 1 },
        { "^[a-zA-Z_][a-zA-Z0-9_]*$", "42abc",    0 },

        /* shorthand classes */
        { "^\\d+$",    "123",     1 },
        { "^\\d+$",    "12a",     0 },
        { "^\\w+$",    "abc_123", 1 },
        { "^\\w+$",    "abc-123", 0 },
        { "^\\s+$",    " \t ",    1 },
        { "^\\s+$",    "ab",      0 },

        /* classes with quantifiers */
        { "^[a-c]+$",  "abcabc",  1 },
        { "^[a-c]+$",  "abd",     0 },
        { "^[a-c]*$",  "",        1 },
        { "^[a-c]?b$", "b",       1 },
        { "^[a-c]?b$", "ab",      1 },
        { "^[a-c]?b$", "db",      0 },

        /* escapes inside classes */
        { "^[\\]]$",   "]",       1 },
        { "^[\\]]$",   "a",       0 },
        { "^[^]]$",    "a",       1 },
        { "^[^]]$",    "]",       0 },
        { "^[\\d]+$",  "123",     1 },
        { "^[\\d]+$",  "12a",     0 },

        /* '.' does not match newline */
        { "^.$",       "a",       1 },
        { "^.$",       "\n",      0 },

        /* --- class parser edge cases (POSIX ']' rules) --- */
        { "^[]]$",       "]",       1 },
        { "^[]]$",       "a",       0 },
        { "^[^]a]$",     "b",       1 },
        { "^[^]a]$",     "]",       0 },
        { "^[^]a]$",     "a",       0 },
        { "^[[]$",       "[",       1 },
        { "^[[]$",       "a",       0 },
        { "^[\\\\]$",    "\\",      1 },
        { "^[\\\\]$",    "a",       0 },
        { "^[a-c-e]+$",  "a-c-e",   1 },
        { "^[a-c-e]+$",  "d",       0 },

        /* classes found by unanchored search */
        { "[0-9]+",      "abc123",  1 },
        { "[0-9]+",      "abc",     0 },
        { "[^a-z]",      "abcD",    1 },
        { "[^a-z]",      "abc",     0 },

        /* escaped metacharacters as atoms, with quantifiers */
        { "^\\**$",      "***",     1 },
        { "^\\**$",      "",        1 },
        { "^\\?+$",      "???",     1 },
        { "^\\?+$",      "?",       1 },
        { "^\\.+$",      "...",     1 },
        { "^\\.+$",      "abc",     0 },
        { "^\\$+$",      "$$$",     1 },
        { "^\\^+$",      "^^",      1 },

        /* '^' and '$' are literal when not in anchor position */
        { "a^b",         "a^b",     1 },
        { "a^b",         "ab",      0 },
        { "a$b",         "a$b",     1 },
        { "a$b",         "ab",      0 },
        { "^a^b$",       "a^b",     1 },
        { "^a$b$",       "a$b",     1 },
    };

    static const ValidCase valid[] = {
        { "",        1 },
        { "^$",      1 },
        { "abc",     1 },
        { "[abc]",   1 },
        { "[^]]",    1 },
        { "[a-z]",   1 },
        { "\\d+",    1 },
        { "[\\]]",   1 },
        { "[a-c]*",  1 },
        { "a*b+c?",  1 },
        { "[]]",     1 },   /* class containing ']'      */
        { "[^]a]",   1 },   /* negated class, ']' first  */
        { "[[]",     1 },   /* class containing '['      */
        { "[\\\\]",  1 },   /* class containing '\\'     */
        { "a$b",     1 },   /* '$' literal in the middle */
        { "a^b",     1 },   /* '^' literal in the middle */

        { "[abc",    0 },   /* unclosed class            */
        { "a[",      0 },   /* unclosed class            */
        { "[]",      0 },   /* unclosed class            */
        { "[^]",     0 },   /* unclosed class            */
        { "a\\",     0 },   /* trailing backslash        */
        { "*abc",    0 },   /* leading quantifier        */
        { "+abc",    0 },   /* leading quantifier        */
        { "?abc",    0 },   /* leading quantifier        */
        { "a**",     0 },   /* consecutive quantifiers   */
        { "a*+",     0 },   /* consecutive quantifiers   */
        { "a?*",     0 },   /* consecutive quantifiers   */
    };

    static const TreeCase trees[] = {
        { "",        "EMPTY\n" },
        { "ab",      "CAT\n  CHAR a\n  CHAR b\n" },
        { "abc",     "CAT\n  CHAR a\n  CAT\n    CHAR b\n    CHAR c\n" },
        { "ab|c",    "ALT\n  CAT\n    CHAR a\n    CHAR b\n  CHAR c\n" },
        { "a(b|c)d", "CAT\n  CHAR a\n  CAT\n    ALT\n      CHAR b\n"
                     "      CHAR c\n    CHAR d\n" },
        { "(ab)*",   "STAR\n  CAT\n    CHAR a\n    CHAR b\n" },
        { "[a-z]+",  "PLUS\n  CLASS\n" },
        { "^a$",     "CAT\n  BOL\n  CAT\n    CHAR a\n    EOL\n" },
        { ".",       "ANY\n" },
        { "a?",      "OPT\n  CHAR a\n" },
        { "a*",      "STAR\n  CHAR a\n" },
        { "(a|b)*c", "CAT\n  STAR\n    ALT\n      CHAR a\n      CHAR b\n"
                     "  CHAR c\n" },
        { "\\d",     "CLASS\n" },
        { "\\.",     "CHAR .\n" },
        { "a**",     "STAR\n  STAR\n    CHAR a\n" },   /* stacking accepted */
        { "()",      "EMPTY\n" },
        { "|",       "EMPTY\n" },
    };

    static const BadPattern bad[] = {
        { "(" },
        { "((a)" },
        { "[abc" },
        { "[^]" },
        { "a\\" },
        { ")" },
        { "a)b" },
        { "*a" },
        { "+a" },
        { "?a" },
    };

    run_cases(phase1, sizeof phase1 / sizeof phase1[0], "Phase 1");
    run_cases(phase2, sizeof phase2 / sizeof phase2[0], "Phase 2");
    run_cases(phase3, sizeof phase3 / sizeof phase3[0], "Phase 3");
    run_valid_cases(valid, sizeof valid / sizeof valid[0], "Phase 3 validation");
    run_tree_cases(trees, sizeof trees / sizeof trees[0], "Phase 4");
    run_bad_patterns(bad, sizeof bad / sizeof bad[0], "Phase 4");
    run_depth_tests();

    printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
    return failures ? 1 : 0;
}
