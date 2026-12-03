/* Table-driven tests. Grows as phases are added. */
#include <stdio.h>

#include "regex.h"

static int failures = 0;

typedef struct {
    const char *pattern;
    const char *text;
    int         expected;   /* 1 = match, 0 = no match */
} Case;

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

    run_cases(phase1, sizeof phase1 / sizeof phase1[0], "Phase 1");
    run_cases(phase2, sizeof phase2 / sizeof phase2[0], "Phase 2");

    printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
    return failures ? 1 : 0;
}
