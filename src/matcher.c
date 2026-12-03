/*
 * The Kernighan & Pike matcher (The Practice of Programming, ch. 9).
 *
 * The whole engine is three mutually recursive functions:
 *   matchhere - does the pattern match at the START of text?
 *   matchstar - handle "c*" at the start of text
 *   regex_match - try every starting position (unless anchored by ^)
 */
#include "regex.h"

static int matchstar(char c, const char *re, const char *text);

/* matchhere: match the pattern at the beginning of text. */
static int matchhere(const char *re, const char *text)
{
    if (re[0] == '\0')                  /* empty pattern matches anything  */
        return 1;

    if (re[1] == '*')                   /* quantifier belongs to re[0]      */
        return matchstar(re[0], re + 2, text);

    if (re[0] == '$' && re[1] == '\0')   /* $ only at the very end          */
        return *text == '\0';

    if (*text != '\0' && (re[0] == '.' || re[0] == *text))
        return matchhere(re + 1, text + 1);

    return 0;
}

/* matchstar: c* at the start of text. Greedy, but tries zero repetitions. */
static int matchstar(char c, const char *re, const char *text)
{
    do {
        if (matchhere(re, text))        /* try the REST of the pattern here */
            return 1;
    } while (*text != '\0' && (*text++ == c || c == '.'));

    return 0;
}

/* regex_match: search for the pattern anywhere in text. */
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
