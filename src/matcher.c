/*
 * Phase 2 matcher: literals, '.', '*', '+', '?', '^', '$', and '\' escapes.
 *
 * The design is still the Kernighan & Pike shape:
 *   matchhere - does the pattern match at the START of text?
 *   matchstar - handle "pat*"
 *   matchplus - handle "pat+"
 *   matchopt  - handle "pat?"
 *   regex_match - try every start position (unless anchored by ^)
 *
 * `literal` tells the repetition helpers whether a '.' is a wildcard (0) or a
 * literal dot that came from an escape (1).
 */
#include "regex.h"

static int matchhere(const char *re, const char *text);

/* Does the single atom `pat` match the character `c`? */
static int atom_matches(char pat, char c, int literal)
{
    return literal ? (c == pat) : (pat == '.' || c == pat);
}

/* pat* : greedy, and also tries zero repetitions. */
static int matchstar(char pat, int literal, const char *re, const char *text)
{
    do {
        if (matchhere(re, text))        /* try the rest of the pattern here */
            return 1;
    } while (*text != '\0' && atom_matches(pat, *text++, literal));

    return 0;
}

/* pat+ : one required repetition, then behave like pat*. */
static int matchplus(char pat, int literal, const char *re, const char *text)
{
    if (*text == '\0' || !atom_matches(pat, *text, literal))
        return 0;

    return matchstar(pat, literal, re, text + 1);
}

/* pat? : try zero repetitions first, then one. */
static int matchopt(char pat, int literal, const char *re, const char *text)
{
    if (matchhere(re, text))
        return 1;

    if (*text != '\0' && atom_matches(pat, *text, literal))
        return matchhere(re, text + 1);

    return 0;
}

static int matchhere(const char *re, const char *text)
{
    if (re[0] == '\0')                  /* empty pattern matches anything  */
        return 1;

    /* Escaped atom: \x matches the literal character x. */
    if (re[0] == '\\' && re[1] != '\0') {
        char lit = re[1];

        if (re[2] == '*') return matchstar(lit, 1, re + 3, text);
        if (re[2] == '+') return matchplus(lit, 1, re + 3, text);
        if (re[2] == '?') return matchopt(lit, 1, re + 3, text);

        if (*text != '\0' && *text == lit)
            return matchhere(re + 2, text + 1);

        return 0;
    }

    if (re[1] == '*') return matchstar(re[0], 0, re + 2, text);
    if (re[1] == '+') return matchplus(re[0], 0, re + 2, text);
    if (re[1] == '?') return matchopt(re[0], 0, re + 2, text);

    if (re[0] == '$' && re[1] == '\0')   /* $ only at the very end          */
        return *text == '\0';

    if (*text != '\0' && (re[0] == '.' || re[0] == *text))
        return matchhere(re + 1, text + 1);

    return 0;
}

int regex_match(const char *re, const char *text)
{
    if (re[0] == '^')                   /* anchored: only position 0        */
        return matchhere(re + 1, text);

    do {
        if (matchhere(re, text))
            return 1;
    } while (*text++ != '\0');

    return 0;
}
