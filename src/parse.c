/*
 * Phase 4 - recursive-descent parser: pattern string -> AST.
 *
 * Grammar (precedence tightest -> loosest: quantifiers, concatenation, '|'):
 *
 *   regex         := alternation
 *   alternation   := concatenation ('|' concatenation)*
 *   concatenation := repetition*
 *   repetition    := atom ('*' | '+' | '?')*
 *   atom          := '(' alternation ')'
 *                  | '.'
 *                  | '^'
 *                  | '$'
 *                  | '[' class ']'
 *                  | '\' CHAR
 *                  | CHAR
 *
 * Design notes:
 *   - Concatenation is built right-associative so it prints the way the
 *     plan's reference trees do: CAT(a, CAT(b, c)).
 *   - An empty concatenation is represented by a NULL pointer. This keeps
 *     empty branches (a|, |a, ()) simple and harmless.
 *   - Every branch of parse_atom consumes at least one character or reports
 *     an error, so the parser cannot loop forever.
 *   - Group nesting is capped by MAX_DEPTH to avoid stack exhaustion.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "regex.h"
#include "nfa.h"

#define MAX_DEPTH 200

typedef struct {
    const char *p;        /* current position in the pattern */
    const char *start;    /* pattern start (for error offsets) */
    char       *err;
    int         errlen;
    int         failed;
    int         depth;
    int         flags;    /* REGEX_ICASE, ... */
} Parser;

struct Regex {
    Node *root;
    int   flags;
    NfaState *nfa;   /* Thompson NFA start state (Phase 8) */
};

/* ---------- errors ---------- */

static void parser_error(Parser *ps, const char *msg)
{
    if (ps->failed)
        return;
    ps->failed = 1;

    if (ps->err != NULL && ps->errlen > 0) {
        snprintf(ps->err, (size_t)ps->errlen,
                 "%s at offset %ld", msg, (long)(ps->p - ps->start));
    }
}

/* ---------- character sets ---------- */

static void bits_add_range(unsigned char bits[256], unsigned char lo,
                           unsigned char hi)
{
    int c;

    if (lo <= hi) {
        for (c = lo; c <= hi; c++)
            bits[c] = 1;
    } else {
        for (c = hi; c <= lo; c++)      /* tolerate [z-a] */
            bits[c] = 1;
    }
}

static void bits_add_escape(unsigned char bits[256], char e)
{
    switch (e) {
        case 'd':
            bits_add_range(bits, '0', '9');
            break;
        case 'w':
            bits_add_range(bits, '0', '9');
            bits_add_range(bits, 'A', 'Z');
            bits_add_range(bits, 'a', 'z');
            bits[(unsigned char)'_'] = 1;
            break;
        case 's':
            bits[(unsigned char)' ']  = 1;
            bits[(unsigned char)'\t'] = 1;
            bits[(unsigned char)'\n'] = 1;
            bits[(unsigned char)'\r'] = 1;
            bits[(unsigned char)'\f'] = 1;
            bits[(unsigned char)'\v'] = 1;
            break;
        default:
            bits[(unsigned char)e] = 1;
            break;
    }
}

/* ---------- forward declarations ---------- */

static Node *parse_alternation(Parser *ps);
static Node *parse_concatenation(Parser *ps);
static Node *parse_repetition(Parser *ps);
static Node *parse_atom(Parser *ps);

/* ---------- atoms ---------- */

static Node *parse_class(Parser *ps)
{
    unsigned char bits[256];
    const char   *q = ps->p + 1;        /* skip '[' */
    int           negate = 0;

    memset(bits, 0, sizeof bits);

    if (*q == '^') {
        negate = 1;
        q++;
    }

    /* A ']' immediately after '[' (or "[^") is a literal member. */
    if (*q == ']') {
        bits[(unsigned char)']'] = 1;
        q++;
    }

    while (*q != '\0' && *q != ']') {
        if (*q == '\\' && q[1] != '\0') {
            bits_add_escape(bits, q[1]);
            q += 2;
            continue;
        }

        {
            unsigned char lo = (unsigned char)*q;

            if (q[1] == '-' && q[2] != '\0' && q[2] != ']') {
                bits_add_range(bits, lo, (unsigned char)q[2]);
                q += 3;
            } else {
                bits[lo] = 1;
                q++;
            }
        }
    }

    if (*q != ']') {
        parser_error(ps, "unclosed character class");
        return NULL;
    }
    q++;

    ps->p = q;

    {
        Node *n = node_class(bits);

        /* Keep the positive set and the negation flag separate so the
         * matcher can apply case folding before deciding membership. */
        if (n != NULL)
            n->negated = (unsigned char)(negate != 0);
        return n;
    }
}

static Node *parse_escape(Parser *ps)
{
    const char *p = ps->p;
    char        e = p[1];

    if (e == '\0') {
        parser_error(ps, "trailing backslash");
        return NULL;
    }

    ps->p = p + 2;

    if (e == 'd' || e == 'w' || e == 's') {
        unsigned char bits[256];

        memset(bits, 0, sizeof bits);
        bits_add_escape(bits, e);
        return node_class(bits);
    }

    return node_char(e);                /* \x is the literal x */
}

static Node *check_node(Parser *ps, Node *n)
{
    if (n == NULL && !ps->failed)
        parser_error(ps, "out of memory");
    return n;
}

static Node *parse_atom(Parser *ps)
{
    char c = *ps->p;

    switch (c) {
        case '(': {
            Node *inner;

            ps->p++;
            if (++ps->depth > MAX_DEPTH) {
                parser_error(ps, "pattern nested too deeply");
                ps->depth--;
                return NULL;
            }

            inner = parse_alternation(ps);
            ps->depth--;

            if (ps->failed) {
                ast_free(inner);
                return NULL;
            }
            if (*ps->p != ')') {
                parser_error(ps, "missing ')'");
                ast_free(inner);
                return NULL;
            }
            ps->p++;
            return inner;               /* groups are non-capturing */
        }
        case '.':
            ps->p++;
            return check_node(ps, node_any());
        case '^':
            ps->p++;
            return check_node(ps, node_bol());
        case '$':
            ps->p++;
            return check_node(ps, node_eol());
        case '[':
            return check_node(ps, parse_class(ps));
        case '\\':
            return check_node(ps, parse_escape(ps));
        case '\0':
            parser_error(ps, "unexpected end of pattern");
            return NULL;
        case '*':
        case '+':
        case '?':
            parser_error(ps, "quantifier with no atom");
            return NULL;
        default:
            ps->p++;
            return check_node(ps, node_char(c));
    }
}

/* ---------- repetition ---------- */

static Node *parse_repetition(Parser *ps)
{
    Node *atom = parse_atom(ps);

    if (ps->failed) {
        ast_free(atom);
        return NULL;
    }

    while (!ps->failed) {
        Node *quantified = NULL;

        if (*ps->p == '*') {
            ps->p++;
            quantified = atom ? node_star(atom) : NULL;
        } else if (*ps->p == '+') {
            ps->p++;
            quantified = atom ? node_plus(atom) : NULL;
        } else if (*ps->p == '?') {
            ps->p++;
            quantified = atom ? node_opt(atom) : NULL;
        } else {
            break;
        }

        if (atom != NULL && quantified == NULL) {
            parser_error(ps, "out of memory");
            return NULL;
        }
        atom = quantified;
    }

    return atom;
}

/* ---------- concatenation (right-associative) ---------- */

static Node *parse_concatenation(Parser *ps)
{
    Node **items = NULL;
    size_t n = 0;
    size_t cap = 0;
    size_t i;
    Node  *result = NULL;

    while (!ps->failed && *ps->p != '\0' &&
           *ps->p != '|' && *ps->p != ')') {
        Node *right = parse_repetition(ps);

        if (ps->failed)
            break;
        if (right == NULL)              /* empty group, e.g. "()" */
            continue;

        if (n == cap) {
            size_t newcap = cap ? cap * 2 : 8;
            Node **tmp = realloc(items, newcap * sizeof *tmp);

            if (tmp == NULL) {
                ast_free(right);
                parser_error(ps, "out of memory");
                break;
            }
            items = tmp;
            cap = newcap;
        }
        items[n++] = right;
    }

    if (ps->failed) {
        for (i = 0; i < n; i++)
            ast_free(items[i]);
        free(items);
        return NULL;
    }

    /* Fold from the right: CAT(a, CAT(b, c)). */
    for (i = n; i > 0; i--) {
        Node *combined = node_cat(items[i - 1], result);

        if (combined == NULL && items[i - 1] != NULL) {
            size_t j;

            /* node_cat already freed items[i-1] and result on OOM. */
            for (j = 0; j < i - 1; j++)
                ast_free(items[j]);
            free(items);
            parser_error(ps, "out of memory");
            return NULL;
        }
        result = combined;
    }

    free(items);
    return result;
}

/* ---------- alternation ---------- */

static Node *parse_alternation(Parser *ps)
{
    Node *left = parse_concatenation(ps);

    if (ps->failed) {
        ast_free(left);
        return NULL;
    }

    while (!ps->failed && *ps->p == '|') {
        Node *right;
        Node *combined;
        int   had_operand;

        ps->p++;
        right = parse_concatenation(ps);
        if (ps->failed) {
            ast_free(left);
            ast_free(right);
            return NULL;
        }

        /*
         * Preserve empty branches: 'a|' means "a or empty". A NULL
         * concatenation is an empty expression, so materialize it as an
         * explicit EMPTY node instead of letting node_alt collapse it away.
         */
        if (left == NULL) {
            left = node_empty();
            if (left == NULL) {
                ast_free(right);
                parser_error(ps, "out of memory");
                return NULL;
            }
        }
        if (right == NULL) {
            right = node_empty();
            if (right == NULL) {
                ast_free(left);
                parser_error(ps, "out of memory");
                return NULL;
            }
        }

        had_operand = 1;
        combined = node_alt(left, right);
        if (combined == NULL && had_operand) {
            parser_error(ps, "out of memory");   /* operands already freed */
            return NULL;
        }
        left = combined;
    }

    return left;
}

/* ---------- public API ---------- */

Regex *regex_compile_ex(const char *pattern, int flags,
                        char *errbuf, int errlen)
{
    Parser ps;
    Regex *re;
    Node  *root;

    if (errbuf != NULL && errlen > 0)
        errbuf[0] = '\0';

    if (pattern == NULL) {
        if (errbuf != NULL && errlen > 0)
            snprintf(errbuf, (size_t)errlen, "null pattern");
        return NULL;
    }

    if ((flags & ~REGEX_ICASE) != 0) {
        if (errbuf != NULL && errlen > 0)
            snprintf(errbuf, (size_t)errlen, "unknown compile flag");
        return NULL;
    }

    re = calloc(1, sizeof *re);
    if (re == NULL) {
        if (errbuf != NULL && errlen > 0)
            snprintf(errbuf, (size_t)errlen, "out of memory");
        return NULL;
    }

    ps.p      = pattern;
    ps.start  = pattern;
    ps.err    = errbuf;
    ps.errlen = errlen;
    ps.failed = 0;
    ps.depth  = 0;
    ps.flags  = flags;

    root = parse_alternation(&ps);

    if (!ps.failed && *ps.p != '\0')
        parser_error(&ps, "unmatched ')'");

    if (ps.failed) {
        ast_free(root);
        free(re);
        return NULL;
    }

    re->root  = root;
    re->flags = flags;

    /* Build the Thompson NFA from the AST (Phase 8).
     * If NFA construction fails, fall back to backtracking (nfa stays NULL). */
    re->nfa = nfa_build(root);

    return re;
}

Regex *regex_compile(const char *pattern, char *errbuf, int errlen)
{
    return regex_compile_ex(pattern, 0, errbuf, errlen);
}

void regex_free(Regex *re)
{
    if (re == NULL)
        return;
    ast_free(re->root);
    nfa_free(re->nfa);      /* Phase 8: free NFA states */
    free(re);
}

const Node *regex_root(const Regex *re)
{
    return re != NULL ? re->root : NULL;
}

int regex_is_icase(const Regex *re)
{
    return re != NULL && (re->flags & REGEX_ICASE) != 0;
}

int regex_has_nfa(const Regex *re)
{
    return re != NULL && re->nfa != NULL;
}

struct NfaState *regex_nfa_get(const Regex *re)
{
    return re != NULL ? re->nfa : NULL;
}
