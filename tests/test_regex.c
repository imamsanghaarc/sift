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

typedef struct {
    const char *pattern;
    const char *text;
    int         start;   /* expected start offset, -1 = no match */
    int         end;     /* expected end offset                   */
} FindCase;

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

static void run_search_cases(const Case *cases, size_t n, const char *phase)
{
    size_t i;

    for (i = 0; i < n; i++) {
        char  err[256];
        Regex *re = regex_compile(cases[i].pattern, err, sizeof err);
        int   got;

        if (re == NULL) {
            printf("FAIL [%s]: compile /%s/ failed: %s\n",
                   phase, cases[i].pattern, err);
            failures++;
            continue;
        }

        got = regex_search(re, cases[i].text);
        if (got != cases[i].expected) {
            printf("FAIL [%s]: search /%s/ on \"%s\" expected %d, got %d\n",
                   phase, cases[i].pattern, cases[i].text,
                   cases[i].expected, got);
            failures++;
        }
        regex_free(re);
    }
}

static void run_find_cases(const FindCase *cases, size_t n, const char *phase)
{
    size_t i;

    for (i = 0; i < n; i++) {
        char        err[256];
        Regex      *re = regex_compile(cases[i].pattern, err, sizeof err);
        const char *ms = NULL;
        const char *me = NULL;
        int         got;

        if (re == NULL) {
            printf("FAIL [%s]: compile /%s/ failed: %s\n",
                   phase, cases[i].pattern, err);
            failures++;
            continue;
        }

        got = regex_find(re, cases[i].text, &ms, &me);

        if (cases[i].start < 0) {
            if (got != 0) {
                printf("FAIL [%s]: find /%s/ on \"%s\" expected no match\n",
                       phase, cases[i].pattern, cases[i].text);
                failures++;
            }
        } else if (!got) {
            printf("FAIL [%s]: find /%s/ on \"%s\" expected [%d,%d), no match\n",
                   phase, cases[i].pattern, cases[i].text,
                   cases[i].start, cases[i].end);
            failures++;
        } else if ((int)(ms - cases[i].text) != cases[i].start ||
                   (int)(me - cases[i].text) != cases[i].end) {
            printf("FAIL [%s]: find /%s/ on \"%s\" expected [%d,%d), got [%d,%d)\n",
                   phase, cases[i].pattern, cases[i].text,
                   cases[i].start, cases[i].end,
                   (int)(ms - cases[i].text), (int)(me - cases[i].text));
            failures++;
        }

        regex_free(re);
    }
}

static void run_match_at_tests(void)
{
    struct {
        const char *pattern;
        const char *text;
        int         expected;   /* -1 = NULL, else end offset */
    } cases[] = {
        { "a+",  "aaa",  3 },
        { "a+",  "bbb", -1 },
        { "^a",  "abc",  1 },
        { "^a",  "xabc", -1 },
        { "",    "abc",  0 },
    };
    size_t i;

    for (i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        char        err[256];
        Regex      *re = regex_compile(cases[i].pattern, err, sizeof err);
        const char *end;

        if (re == NULL) {
            printf("FAIL [Phase 5 match_at]: compile /%s/ failed: %s\n",
                   cases[i].pattern, err);
            failures++;
            continue;
        }

        end = regex_match_at(re, cases[i].text);

        if (cases[i].expected < 0) {
            if (end != NULL) {
                printf("FAIL [Phase 5 match_at]: /%s/ on \"%s\" expected NULL\n",
                       cases[i].pattern, cases[i].text);
                failures++;
            }
        } else if (end == NULL ||
                   (int)(end - cases[i].text) != cases[i].expected) {
            printf("FAIL [Phase 5 match_at]: /%s/ on \"%s\" expected end %d, got %s\n",
                   cases[i].pattern, cases[i].text, cases[i].expected,
                   end != NULL ? "another value" : "NULL");
            failures++;
        }
        regex_free(re);
    }
}

static void run_icase_tests(void)
{
    static const Case cases[] = {
        /* literal folding */
        { "foo",      "FOO",       1 },
        { "foo",      "Foo",       1 },
        { "foo",      "bar",       0 },
        { "^FOO$",    "foo",       1 },
        { "^FoO$",    "fOo",       1 },

        /* classes are folded before negation is applied */
        { "[a-z]+",   "ABC",       1 },
        { "[A-Z]+",   "abc",       1 },
        { "[^a-z]+",  "ABC",       0 },
        { "[^a-z]+",  "123",       1 },
        { "[^A-Z]+",  "abc",       0 },
        { "[^A-Z]+",  "123",       1 },
        { "[abc]",    "B",         1 },
        { "[^abc]",   "B",         0 },
        { "[^abc]",   "z",         1 },

        /* escapes still mean what they mean */
        { "\\d+",     "123",       1 },
        { "\\w+",     "ABC_123",   1 },
        { "\\.",      "x.y",       1 },
        { "\\.",      "xzy",       0 },
    };
    size_t i;

    for (i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        char  err[256];
        Regex *re = regex_compile_ex(cases[i].pattern, REGEX_ICASE,
                                     err, sizeof err);
        int   got;

        if (re == NULL) {
            printf("FAIL [Phase 6 icase]: compile /%s/ failed: %s\n",
                   cases[i].pattern, err);
            failures++;
            continue;
        }
        got = regex_search(re, cases[i].text);
        if (got != cases[i].expected) {
            printf("FAIL [Phase 6 icase]: /%s/ on \"%s\" expected %d, got %d\n",
                   cases[i].pattern, cases[i].text,
                   cases[i].expected, got);
            failures++;
        }
        regex_free(re);
    }

    /* Without the flag, matching must remain case-sensitive. */
    {
        char  err[256];
        Regex *re = regex_compile("foo", err, sizeof err);

        if (re == NULL) {
            printf("FAIL [Phase 6 icase]: plain compile failed: %s\n", err);
            failures++;
        } else {
            if (regex_search(re, "FOO")) {
                printf("FAIL [Phase 6 icase]: plain /foo/ matched FOO\n");
                failures++;
            }
            if (regex_is_icase(re)) {
                printf("FAIL [Phase 6 icase]: plain compile reports icase\n");
                failures++;
            }
            regex_free(re);
        }
    }

    /* A span check to make sure folding reaches regex_find, not only search. */
    {
        char        err[256];
        Regex      *re = regex_compile_ex("[A-Z]+", REGEX_ICASE,
                                          err, sizeof err);
        const char *ms = NULL;
        const char *me = NULL;

        if (re == NULL) {
            printf("FAIL [Phase 6 icase]: span compile failed: %s\n", err);
            failures++;
        } else {
            if (!regex_find(re, "xxabcYY", &ms, &me) ||
                ms == NULL || me == NULL ||
                (int)(ms - "xxabcYY") != 0 ||
                (int)(me - "xxabcYY") != 7) {
                printf("FAIL [Phase 6 icase]: span for /[A-Z]+/ on xxabcYY\n");
                failures++;
            }
            if (!regex_is_icase(re)) {
                printf("FAIL [Phase 6 icase]: flag not reported\n");
                failures++;
            }
            regex_free(re);
        }
    }

    /* Unknown flag bits must be rejected without leaking. */
    {
        char  err[256];
        Regex *re = regex_compile_ex("a", 0x1000, err, sizeof err);

        if (re != NULL) {
            printf("FAIL [Phase 6 icase]: unknown flag accepted\n");
            failures++;
            regex_free(re);
        } else if (strstr(err, "flag") == NULL) {
            printf("FAIL [Phase 6 icase]: wrong unknown-flag message: %s\n",
                   err);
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
        { "|",       "ALT\n  EMPTY\n  EMPTY\n" },
        { "a|",      "ALT\n  CHAR a\n  EMPTY\n" },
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

    static const Case phase5[] = {
        /* Appendix C Phase 5 */
        { "a|b",          "b",        1 },
        { "cat|dog",      "hotdog",   1 },
        { "(ab)+",        "ababab",   1 },
        { "(ab)+",        "aba",      1 },
        { "(ab|cd)*e",    "abcdabe",  1 },
        { "^(foo|bar)$",  "foo",      1 },
        { "^(foo|bar)$",  "xfoo",     0 },

        /* done-when checklist */
        { "(ab|cd)*e",    "abcdabe",  1 },
        { "a|b|c",        "zzb",      1 },

        /* groups and alternation */
        { "(a|b)*c",      "ababc",    1 },
        { "(a|b)*c",      "abx",      0 },
        { "a(b|c)d",      "abd",      1 },
        { "a(b|c)d",      "acd",      1 },
        { "a(b|c)d",      "abcd",     0 },

        /* anchors */
        { "^abc$",        "abc",      1 },
        { "^abc$",        "xabc",     0 },
        { "^$",           "",         1 },
        { "^$",           "a",        0 },
        { "^$",           "\n",       1 },
        { "$",            "abc",      1 },
        { "^",            "abc",      1 },

        /* '.' and newline handling */
        { ".",            "\n",       0 },
        { ".",            "a\nb",     1 },
        { "^b",           "a\nb",     1 },
        { "b$",           "a\nb",     1 },

        /* classes and shorthand through the AST */
        { "^\\d+$",       "123",      1 },
        { "^\\d+$",       "12a",      0 },
        { "^[a-c]+$",     "abcabc",   1 },
        { "^[^0-9]+$",    "abc",      1 },
        { "^[^0-9]+$",    "abc1",     0 },
        { "^[\\]]$",      "]",        1 },

        /* quantifiers */
        { "a*b",          "aaab",     1 },
        { "a*b",          "b",        1 },
        { "a*b",          "ac",       0 },
        { "a?b",          "b",        1 },
        { "a?b",          "ab",       1 },

        /* zero-width guards must terminate */
        { "(a*)*", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", 1 },
        { "(a*)+", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", 1 },
        { "(a*)*",        "aaa",      1 },
        { "(a*)*b",       "aaab",     1 },
        { "()*",          "abc",      1 },

        /* Appendix C Phase 5 extras */
        { "a+",           "",         0 },

        /* empty alternation branches mean "or empty" */
        { "a|",           "zzz",      1 },
        { "|a",           "zzz",      1 },
        { "|",            "zzz",      1 },
        { "a||b",         "zzz",      1 },
        { "C||1.B",       "zzz",      1 },
        { "(a|)b",        "xb",       1 },
        { "a|",           "aaa",      1 },

        /* '^' / '$' are anchors everywhere now; escape for literals */
        { "a^b",          "a^b",      0 },
        { "a\\^b",        "a^b",      1 },
        { "a$b",          "a$b",      0 },
        { "a\\$b",        "a$b",      1 },

        /* empty pattern matches everywhere */
        { "",             "abc",      1 },
        { "",             "",         1 },

        { "xyz",          "abc",      0 },
    };

    static const FindCase finds[] = {
        { "a+",          "baaa",           1, 4 },
        { "a|ab",        "ab",             0, 2 },   /* leftmost-longest */
        { "[0-9]+",      "abc123def456",   3, 6 },
        { "(ab|cd)*e",   "xxabcdabeyy",    2, 9 },
        { "^b",          "abc",           -1, -1 },
        { "c$",          "abc",            2, 3 },
        { "b$",          "abc",           -1, -1 },
        { ".",           "a\nb",           0, 1 },
        { "b",           "a\nb",           2, 3 },
        { "a*",          "bbb",            0, 0 },   /* zero-length match */
        { "a*",          "aaab",           0, 3 },   /* greedy           */
        { "$",           "abc",            3, 3 },
        { "",            "abc",            0, 0 },
        { "^$",          "",               0, 0 },
        { "(a*)*",       "aaa",            0, 3 },
        { "(a|aa)+",     "aaaa",           0, 4 },
        { "x|y",         "zzz",           -1, -1 },
        { "a|bc",        "zabc",           1, 2 },   /* leftmost wins    */

        /* Appendix C Phase 5 -o extraction cases */
        { "[0-9]+",      "abc123def",       3, 6 },
        { "[a-z]+@[a-z]+", "mail me: a@b ok", 9, 12 },
        { "\\d\\d",      "x42y",            1, 3 },

        /* empty alternation branches */
        { "a|",          "abc",            0, 1 },   /* longest: 'a'   */
        { "|a",          "abc",            0, 1 },   /* longest: 'a'   */
        { "|",           "abc",            0, 0 },   /* zero-width     */
        { "a||b",        "zzz",            0, 0 },
    };

    run_cases(phase1, sizeof phase1 / sizeof phase1[0], "Phase 1");
    run_cases(phase2, sizeof phase2 / sizeof phase2[0], "Phase 2");
    run_cases(phase3, sizeof phase3 / sizeof phase3[0], "Phase 3");
    run_valid_cases(valid, sizeof valid / sizeof valid[0], "Phase 3 validation");
    run_tree_cases(trees, sizeof trees / sizeof trees[0], "Phase 4");
    run_bad_patterns(bad, sizeof bad / sizeof bad[0], "Phase 4");
    run_depth_tests();
    run_search_cases(phase5, sizeof phase5 / sizeof phase5[0], "Phase 5");
    run_find_cases(finds, sizeof finds / sizeof finds[0], "Phase 5");
    run_icase_tests();
    run_match_at_tests();

    printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
    return failures ? 1 : 0;
}
