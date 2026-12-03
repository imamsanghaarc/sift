/*
 * Phase 3 matcher: literals, '.', '*', '+', '?', '^', '$', '\' escapes,
 * and character classes ([abc], [^abc], [a-z], \d, \w, \s).
 *
 * Design:
 *   parse_atom()  turns ONE atom of the pattern into an Atom descriptor and
 *                 returns the position just after that atom.
 *   match_atom()  tests one input character against an Atom.
 *   matchhere()   matches the pattern at the start of text.
 *   matchstar() / matchplus() / matchopt() handle the quantifiers for ANY
 *                 atom type, including classes.
 *   regex_match() tries every start position unless anchored by '^'.
 *   regex_check() validates the pattern up front (CLI calls it once).
 *
 * Semantics (documented and tested):
 *   '.' matches any character except '\0' and '\n'.
 *   '^' is special only at the very start; elsewhere it is a literal '^'.
 *   '$' is special only at the very end; elsewhere it is a literal '$'.
 *   A quantifier applies to the single preceding atom.
 *   Consecutive quantifiers and a leading quantifier are rejected by
 *   regex_check().
 */
#include <stdio.h>

#include "regex.h"

enum AtomType {
    A_LIT,
    A_ANY,
    A_CLASS,
    A_DIGIT,
    A_WORD,
    A_SPACE
};

typedef struct {
    int           type;
    unsigned char lit;        /* A_LIT */
    const char   *cls_start;  /* A_CLASS: points at '['      */
    const char   *cls_end;    /* A_CLASS: points just past ']' */
} Atom;

/* ---------- character predicates ---------- */

static int is_digit(unsigned char c)
{
    return c >= '0' && c <= '9';
}

static int is_word(unsigned char c)
{
    return is_digit(c) ||
           (c >= 'a' && c <= 'z') ||
           (c >= 'A' && c <= 'Z') ||
           c == '_';
}

static int is_space(unsigned char c)
{
    return c == ' ' || c == '\t' || c == '\n' ||
           c == '\r' || c == '\f' || c == '\v';
}

/* ---------- character classes ---------- */

/* Returns the position just past the closing ']', or NULL if unclosed.
 * A ']' immediately after '[' (or after "[^") is a literal member. */
static const char *find_class_end(const char *re)
{
    const char *p = re + 1;            /* skip '['                    */

    if (*p == '^') p++;
    if (*p == ']') p++;                /* first ']' is literal        */

    while (*p != '\0') {
        if (*p == '\\' && p[1] != '\0') {
            p += 2;                    /* skip escaped character      */
            continue;
        }
        if (*p == ']')
            return p + 1;
        p++;
    }
    return NULL;
}

/* Does `c` belong to the class between start ('[') and end (past ']')? */
static int class_contains(const char *start, const char *end, unsigned char c)
{
    const char *p = start + 1;         /* skip '['                    */
    const char *close = end - 1;       /* the closing ']'             */
    int negate = 0;
    int matched = 0;

    if (p < close && *p == '^') {
        negate = 1;
        p++;
    }

    /* A ']' as the first member is literal. */
    if (p < close && *p == ']') {
        if (c == ']') matched = 1;
        p++;
    }

    while (p < close) {
        unsigned char lo;

        /* Escaped item inside the class. */
        if (*p == '\\' && p + 1 < close) {
            p++;
            switch (*p) {
                case 'd': if (is_digit(c)) matched = 1; break;
                case 'w': if (is_word(c))  matched = 1; break;
                case 's': if (is_space(c)) matched = 1; break;
                default:  if (c == (unsigned char)*p) matched = 1; break;
            }
            p++;
            continue;
        }

        lo = (unsigned char)*p++;

        /* Range: lo-hi */
        if (p + 1 < close && *p == '-') {
            unsigned char hi = (unsigned char)p[1];

            if (lo <= hi) {
                if (c >= lo && c <= hi) matched = 1;
            } else {
                if (c >= hi && c <= lo) matched = 1;   /* tolerate z-a */
            }
            p += 2;
        } else {
            if (c == lo) matched = 1;
        }
    }

    return negate ? !matched : matched;
}

/* ---------- atoms ---------- */

/* Parse one atom. Returns the position after it, or NULL if malformed. */
static const char *parse_atom(const char *re, Atom *a)
{
    a->lit = 0;
    a->cls_start = NULL;
    a->cls_end = NULL;

    if (re[0] == '\\') {
        if (re[1] == '\0')
            return NULL;               /* trailing backslash          */

        switch (re[1]) {
            case 'd': a->type = A_DIGIT; return re + 2;
            case 'w': a->type = A_WORD;  return re + 2;
            case 's': a->type = A_SPACE; return re + 2;
            default:
                a->type = A_LIT;
                a->lit  = (unsigned char)re[1];
                return re + 2;
        }
    }

    if (re[0] == '.') {
        a->type = A_ANY;
        return re + 1;
    }

    if (re[0] == '[') {
        const char *end = find_class_end(re);

        if (end == NULL)
            return NULL;               /* unclosed class              */

        a->type      = A_CLASS;
        a->cls_start = re;
        a->cls_end   = end;
        return end;
    }

    a->type = A_LIT;
    a->lit  = (unsigned char)re[0];
    return re + 1;
}

/* Does one input character match this atom? Caller guarantees c != '\0'. */
static int match_atom(const Atom *a, unsigned char c)
{
    switch (a->type) {
        case A_LIT:   return c == a->lit;
        case A_ANY:   return c != '\n';
        case A_CLASS: return class_contains(a->cls_start, a->cls_end, c);
        case A_DIGIT: return is_digit(c);
        case A_WORD:  return is_word(c);
        case A_SPACE: return is_space(c);
    }
    return 0;
}

/* ---------- matching ---------- */

static int matchhere(const char *re, const char *text);

static int matchstar(const Atom *a, const char *rest, const char *text)
{
    do {
        if (matchhere(rest, text))
            return 1;
    } while (*text != '\0' && match_atom(a, (unsigned char)*text++));

    return 0;
}

static int matchplus(const Atom *a, const char *rest, const char *text)
{
    if (*text == '\0' || !match_atom(a, (unsigned char)*text))
        return 0;

    return matchstar(a, rest, text + 1);
}

static int matchopt(const Atom *a, const char *rest, const char *text)
{
    if (matchhere(rest, text))
        return 1;

    if (*text != '\0' && match_atom(a, (unsigned char)*text))
        return matchhere(rest, text + 1);

    return 0;
}

static int matchhere(const char *re, const char *text)
{
    Atom a;
    const char *next;

    if (re[0] == '\0')
        return 1;

    if (re[0] == '$' && re[1] == '\0')
        return *text == '\0';

    next = parse_atom(re, &a);
    if (next == NULL)
        return 0;                      /* malformed; regex_check warns */

    if (*next == '*') return matchstar(&a, next + 1, text);
    if (*next == '+') return matchplus(&a, next + 1, text);
    if (*next == '?') return matchopt(&a, next + 1, text);

    if (*text != '\0' && match_atom(&a, (unsigned char)*text))
        return matchhere(next, text + 1);

    return 0;
}

int regex_match(const char *re, const char *text)
{
    if (re[0] == '^')
        return matchhere(re + 1, text);

    do {
        if (matchhere(re, text))
            return 1;
    } while (*text++ != '\0');

    return 0;
}

/* ---------- validation ---------- */

static int check_fail(char *errbuf, size_t errlen,
                      const char *msg, const char *near)
{
    if (errbuf != NULL && errlen > 0) {
        if (near != NULL)
            snprintf(errbuf, errlen, "%s near \"%s\"", msg, near);
        else
            snprintf(errbuf, errlen, "%s", msg);
    }
    return 0;
}

int regex_check(const char *pattern, char *errbuf, size_t errlen)
{
    const char *p = pattern;
    int have_atom = 0;
    int last_was_quant = 0;

    if (errbuf != NULL && errlen > 0)
        errbuf[0] = '\0';

    if (pattern == NULL)
        return check_fail(errbuf, errlen, "null pattern", NULL);

    if (*p == '^') p++;

    while (*p != '\0') {
        Atom a;
        const char *next;

        if (*p == '$' && p[1] == '\0') {
            p++;
            break;
        }

        if (*p == '*' || *p == '+' || *p == '?') {
            if (!have_atom)
                return check_fail(errbuf, errlen,
                                  "quantifier with no atom", p);
            if (last_was_quant)
                return check_fail(errbuf, errlen,
                                  "consecutive quantifiers", p);
            last_was_quant = 1;
            p++;
            continue;
        }

        next = parse_atom(p, &a);
        if (next == NULL) {
            if (*p == '[')
                return check_fail(errbuf, errlen,
                                  "unclosed character class", p);
            if (*p == '\\')
                return check_fail(errbuf, errlen,
                                  "trailing backslash", p);
            return check_fail(errbuf, errlen, "malformed pattern", p);
        }

        p = next;
        have_atom = 1;
        last_was_quant = 0;
    }

    return 1;
}
