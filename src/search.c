/*
 * Phase 5 - AST matcher.
 *
 * The matcher walks the AST and returns a set of every position where the
 * node can finish. Collecting *all* ends and then choosing the farthest is
 * what gives correct greedy, leftmost-longest behaviour without special
 * cases for each quantifier.
 *
 * Zero-width protection: a STAR expands each reachable position exactly once
 * (ps_has check), so children that can match the empty string, such as
 * (a*)*, cannot loop forever.
 *
 * Every PosSet returned by match_node is owned by the caller and must be
 * freed with ps_free.
 */
#include <stdlib.h>

#include "regex.h"
#include "nfa.h"

typedef struct PosSet {
    const char    *pos;
    struct PosSet *next;
} PosSet;

typedef struct {
    const char *subject_start;   /* start of the whole line/subject */
    int         icase;           /* ASCII case-insensitive matching  */
} MatchCtx;

/* ASCII-only case folding: the engine must not depend on the C locale. */
static unsigned char ascii_fold(unsigned char c)
{
    if (c >= 'A' && c <= 'Z')
        return (unsigned char)(c - 'A' + 'a');
    return c;
}

/* ---------- position sets ---------- */

static int ps_has(const PosSet *set, const char *pos)
{
    for (; set != NULL; set = set->next) {
        if (set->pos == pos)
            return 1;
    }
    return 0;
}

static PosSet *ps_add(PosSet *set, const char *pos)
{
    PosSet *n;

    if (ps_has(set, pos))
        return set;

    n = malloc(sizeof *n);
    if (n == NULL)
        return set;                     /* best effort on OOM */

    n->pos  = pos;
    n->next = set;
    return n;
}

static void ps_free(PosSet *set)
{
    while (set != NULL) {
        PosSet *next = set->next;
        free(set);
        set = next;
    }
}

/* Union of two owned sets. Frees `b`; returns the combined set. */
static PosSet *ps_union(PosSet *a, PosSet *b)
{
    PosSet *p;

    for (p = b; p != NULL; p = p->next)
        a = ps_add(a, p->pos);
    ps_free(b);
    return a;
}

static const char *pick_longest(const PosSet *set)
{
    const char *best = NULL;

    for (; set != NULL; set = set->next) {
        if (best == NULL || set->pos > best)
            best = set->pos;
    }
    return best;
}

/* ---------- matcher ---------- */

static PosSet *match_node(const Node *n, const char *text,
                          const MatchCtx *ctx);

/* child* : every position reachable by zero or more repetitions. */
static PosSet *match_star(const Node *child, const char *text,
                          const MatchCtx *ctx)
{
    PosSet *reach = ps_add(NULL, text);
    PosSet *front = ps_add(NULL, text);

    while (front != NULL) {
        PosSet *nextfront = NULL;
        PosSet *p;

        for (p = front; p != NULL; p = p->next) {
            PosSet *ends = match_node(child, p->pos, ctx);
            PosSet *q;

            for (q = ends; q != NULL; q = q->next) {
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

    return reach;
}

static PosSet *match_node(const Node *n, const char *text,
                          const MatchCtx *ctx)
{
    if (n == NULL || n->type == N_EMPTY)
        return ps_add(NULL, text);

    switch (n->type) {
        case N_CHAR:
            if (*text != '\0') {
                unsigned char a = (unsigned char)*text;
                unsigned char b = (unsigned char)n->ch;

                if (a == b || (ctx->icase && ascii_fold(a) == ascii_fold(b)))
                    return ps_add(NULL, text + 1);
            }
            return NULL;

        case N_ANY:
            if (*text != '\0' && *text != '\n')
                return ps_add(NULL, text + 1);
            return NULL;

        case N_BOL:
            if (text == ctx->subject_start || text[-1] == '\n')
                return ps_add(NULL, text);
            return NULL;

        case N_EOL:
            if (*text == '\0' || *text == '\n')
                return ps_add(NULL, text);
            return NULL;

        case N_CLASS:
            if (*text != '\0') {
                unsigned char c = (unsigned char)*text;
                int           in = n->bits[c];

                if (ctx->icase) {
                    if (c >= 'A' && c <= 'Z')
                        in |= n->bits[(unsigned char)(c - 'A' + 'a')];
                    else if (c >= 'a' && c <= 'z')
                        in |= n->bits[(unsigned char)(c - 'a' + 'A')];
                }
                if (n->negated)
                    in = !in;
                if (in)
                    return ps_add(NULL, text + 1);
            }
            return NULL;

        case N_ALT:
            return ps_union(match_node(n->left, text, ctx),
                            match_node(n->right, text, ctx));

        case N_CAT: {
            PosSet *out = NULL;
            PosSet *a = match_node(n->left, text, ctx);
            PosSet *p;

            for (p = a; p != NULL; p = p->next) {
                PosSet *b = match_node(n->right, p->pos, ctx);
                PosSet *q;

                for (q = b; q != NULL; q = q->next)
                    out = ps_add(out, q->pos);
                ps_free(b);
            }
            ps_free(a);
            return out;
        }

        case N_STAR:
            return match_star(n->left, text, ctx);

        case N_PLUS: {
            PosSet *first = match_node(n->left, text, ctx);
            PosSet *out = NULL;
            PosSet *p;

            for (p = first; p != NULL; p = p->next) {
                PosSet *rest = match_star(n->left, p->pos, ctx);

                out = ps_union(out, rest);
            }
            ps_free(first);
            return out;
        }

        case N_OPT:
            return ps_union(match_node(n->left, text, ctx),
                            ps_add(NULL, text));

        case N_EMPTY:
            return ps_add(NULL, text);
    }

    return NULL;
}

/* ---------- top-level search ---------- */

static int find_core(const Regex *re, const char *subject, const char *from,
                     const char **match_start, const char **match_end)
{
    MatchCtx   ctx;
    const char *start;

    if (re == NULL || subject == NULL || from == NULL)
        return 0;

    ctx.subject_start = subject;
    ctx.icase         = regex_is_icase(re);

    for (start = from; ; start++) {
        PosSet     *ends = match_node(regex_root(re), start, &ctx);
        const char *best;

        if (ends != NULL) {
            best = pick_longest(ends);
            ps_free(ends);

            if (match_start != NULL) *match_start = start;
            if (match_end != NULL)   *match_end   = best;
            return 1;
        }

        if (*start == '\0')
            break;
    }

    return 0;
}

int regex_find_from(const Regex *re, const char *line, const char *from,
                    const char **match_start, const char **match_end)
{
    if (regex_has_nfa(re))
        return nfa_find_from(regex_nfa_get(re), line, from,
                             regex_is_icase(re), match_start, match_end);
    return find_core(re, line, from, match_start, match_end);
}

int regex_find(const Regex *re, const char *line,
               const char **match_start, const char **match_end)
{
    if (line == NULL)
        return 0;
    if (regex_has_nfa(re))
        return nfa_find(regex_nfa_get(re), line, regex_is_icase(re),
                        match_start, match_end);
    return find_core(re, line, line, match_start, match_end);
}

int regex_search(const Regex *re, const char *line)
{
    return regex_find(re, line, NULL, NULL);
}

const char *regex_match_at(const Regex *re, const char *text)
{
    if (regex_has_nfa(re))
        return nfa_match_at(regex_nfa_get(re), text, regex_is_icase(re));

    MatchCtx   ctx;
    PosSet     *ends;
    const char *best;

    if (re == NULL || text == NULL)
        return NULL;

    ctx.subject_start = text;
    ctx.icase         = regex_is_icase(re);
    ends = match_node(regex_root(re), text, &ctx);
    if (ends == NULL)
        return NULL;

    best = pick_longest(ends);
    ps_free(ends);
    return best;
}
