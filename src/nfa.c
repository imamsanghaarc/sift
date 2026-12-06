/*
 * Phase 8 - Thompson NFA (linear-time engine).
 *
 * Builds an NFA from the AST using Thompson construction and simulates it
 * in O(n * m) time, where n is the number of NFA states and m is the text
 * length. Replaces the exponential backtracking matcher for pathological
 * cases like (a+)+$ on aaaa...b.
 *
 * The CLI and parser are unchanged; only the matching engine is swapped.
 */

#include <stdlib.h>
#include <string.h>

#include "regex.h"
#include "nfa.h"

/* ---- ASCII case folding (engine must not depend on the C locale) ---- */

static unsigned char ascii_fold(unsigned char c)
{
    if (c >= 'A' && c <= 'Z')
        return (unsigned char)(c - 'A' + 'a');
    return c;
}

/* ---- state allocation and tracking (for bulk freeing) ---- */

static NfaState **all_states;
static int        n_all_states;
static int        cap_all_states;
static int        nfa_listid;   /* monotonic, never resets */

static void track_state(NfaState *s)
{
    if (n_all_states == cap_all_states) {
        int newcap = cap_all_states ? cap_all_states * 2 : 64;
        NfaState **ns = realloc(all_states, newcap * sizeof *ns);
        if (ns == NULL)
            return;                       /* best effort: untracked state leaks */
        all_states = ns;
        cap_all_states = newcap;
    }
    all_states[n_all_states++] = s;
}

static NfaState *nfa_state(NfaType type, char ch,
                           NfaState *out1, NfaState *out2)
{
    NfaState *s = calloc(1, sizeof *s);
    if (s == NULL)
        return NULL;

    track_state(s);

    s->type  = type;
    s->ch    = ch;
    s->out1  = out1;
    s->out2  = out2;
    return s;
}

/* ---- dangling pointer lists for Thompson construction ---- */

typedef struct PtrList {
    NfaState **out;
    struct PtrList *next;
} PtrList;

typedef struct {
    NfaState *start;
    PtrList  *out;
} Frag;

static PtrList *ptrlist(NfaState **out)
{
    PtrList *l = malloc(sizeof *l);
    if (l == NULL)
        return NULL;
    l->out = out;
    l->next = NULL;
    return l;
}

static PtrList *append(PtrList *l1, PtrList *l2)
{
    PtrList *old = l1;
    while (l1 != NULL && l1->next != NULL)
        l1 = l1->next;
    if (l1 == NULL)
        return l2;
    l1->next = l2;
    return old;
}

static void patch(PtrList *l, NfaState *s)
{
    while (l != NULL) {
        *l->out = s;
        l = l->next;
    }
}

static void ptrlist_free(PtrList *l)
{
    while (l != NULL) {
        PtrList *next = l->next;
        free(l);
        l = next;
    }
}

/* ---- Thompson construction from AST ---- */

static Frag build(Node *n)
{
    Frag f = { NULL, NULL };
    NfaState *split;

    if (n == NULL) {
        /* NULL child => empty (epsilon pass-through) */
        NfaState *s = nfa_state(NFA_EMPTY, 0, NULL, NULL);
        f.start = s;
        f.out = ptrlist(&s->out1);
        return f;
    }

    switch (n->type) {
        case N_CHAR: {
            NfaState *s = nfa_state(NFA_CHAR, n->ch, NULL, NULL);
            f.start = s;
            f.out = ptrlist(&s->out1);
            break;
        }
        case N_ANY: {
            NfaState *s = nfa_state(NFA_ANY, 0, NULL, NULL);
            f.start = s;
            f.out = ptrlist(&s->out1);
            break;
        }
        case N_CLASS: {
            NfaState *s = nfa_state(NFA_CLASS, 0, NULL, NULL);
            memcpy(s->bits, n->bits, sizeof s->bits);
            s->negated = n->negated;
            f.start = s;
            f.out = ptrlist(&s->out1);
            break;
        }
        case N_BOL: {
            NfaState *s = nfa_state(NFA_BOL, 0, NULL, NULL);
            f.start = s;
            f.out = ptrlist(&s->out1);
            break;
        }
        case N_EOL: {
            NfaState *s = nfa_state(NFA_EOL, 0, NULL, NULL);
            f.start = s;
            f.out = ptrlist(&s->out1);
            break;
        }
        case N_EMPTY: {
            NfaState *s = nfa_state(NFA_EMPTY, 0, NULL, NULL);
            f.start = s;
            f.out = ptrlist(&s->out1);
            break;
        }
        case N_CAT: {
            Frag a = build(n->left);
            Frag b = build(n->right);
            patch(a.out, b.start);
            f.start = a.start;
            f.out = b.out;
            break;
        }
        case N_ALT: {
            Frag a = build(n->left);
            Frag b = build(n->right);
            split = nfa_state(NFA_SPLIT, 0, a.start, b.start);
            f.start = split;
            f.out = append(a.out, b.out);
            break;
        }
        case N_STAR: {
            Frag a = build(n->left);
            split = nfa_state(NFA_SPLIT, 0, a.start, NULL);
            patch(a.out, split);
            f.start = split;
            f.out = ptrlist(&split->out2);
            break;
        }
        case N_PLUS: {
            Frag a = build(n->left);
            split = nfa_state(NFA_SPLIT, 0, a.start, NULL);
            patch(a.out, split);
            f.start = a.start;
            f.out = ptrlist(&split->out2);
            break;
        }
        case N_OPT: {
            Frag a = build(n->left);
            split = nfa_state(NFA_SPLIT, 0, a.start, NULL);
            f.start = split;
            f.out = append(ptrlist(&split->out2), a.out);
            break;
        }
        default:
            break;
    }
    return f;
}

NfaState *nfa_build(const Node *root)
{
    Frag   f;
    NfaState *match;

    if (root == NULL)
        return NULL;

    f = build((Node *)root);   /* cast away const; AST is not modified */

    /* Add a MATCH state and patch all dangling outs to it */
    match = nfa_state(NFA_MATCH, 0, NULL, NULL);
    if (match == NULL)
        return NULL;
    patch(f.out, match);
    ptrlist_free(f.out);

    return f.start;
}

void nfa_free(NfaState *start)
{
    int i;
    (void)start;
    for (i = 0; i < n_all_states; i++)
        free(all_states[i]);
    free(all_states);
    all_states = NULL;
    n_all_states = cap_all_states = 0;
}

/* ---- state list for simulation ---- */

typedef struct {
    NfaState **s;
    int        n;
    int        cap;
} StateList;

static void sl_init(StateList *l)
{
    l->s = NULL;
    l->n = l->cap = 0;
}

static void sl_add(StateList *l, NfaState *s)
{
    if (l->n == l->cap) {
        int newcap = l->cap ? l->cap * 2 : 16;
        NfaState **ns = realloc(l->s, newcap * sizeof *ns);
        if (ns == NULL)
            return;
        l->s = ns;
        l->cap = newcap;
    }
    l->s[l->n++] = s;
}

static void sl_clear(StateList *l)
{
    l->n = 0;
}

static void sl_free(StateList *l)
{
    free(l->s);
    l->s = NULL;
    l->n = l->cap = 0;
}

/* ---- NFA simulation ---- */

/* Add state s and all states reachable via epsilon transitions to clist.
 * `text` is the current position in the subject (used for BOL/EOL checks).
 * `listid` prevents re-processing a state within the same step. */
static void addstate(NfaState *s, StateList *clist, int listid,
                     const char *subject_start, const char *text)
{
    if (s == NULL || s->lastlist == listid)
        return;
    s->lastlist = listid;

    switch (s->type) {
        case NFA_SPLIT:
            addstate(s->out1, clist, listid, subject_start, text);
            addstate(s->out2, clist, listid, subject_start, text);
            break;
        case NFA_EMPTY:
            addstate(s->out1, clist, listid, subject_start, text);
            break;
        case NFA_BOL:
            if (text == subject_start || text[-1] == '\n')
                addstate(s->out1, clist, listid, subject_start, text);
            break;
        case NFA_EOL:
            if (*text == '\0' || *text == '\n')
                addstate(s->out1, clist, listid, subject_start, text);
            break;
        default:
            sl_add(clist, s);
            break;
    }
}

/* Advance every state in clist that matches character c, adding successors
 * to nlist. `text` points one past the character just consumed (for BOL/EOL
 * checks in addstate). */
static void step(StateList *clist, StateList *nlist, int c, int icase,
                 int listid, const char *subject_start, const char *text)
{
    int i;
    unsigned char uc = (unsigned char)c;
    unsigned char fc = icase ? ascii_fold(uc) : uc;

    for (i = 0; i < clist->n; i++) {
        NfaState *s = clist->s[i];
        int hit = 0;

        switch (s->type) {
            case NFA_CHAR:
                if (c != '\0') {
                    unsigned char sc = (unsigned char)s->ch;
                    unsigned char sf = icase ? ascii_fold(sc) : sc;
                    hit = (uc == sc || (icase && fc == sf));
                }
                break;
            case NFA_ANY:
                hit = (c != '\0' && c != '\n');
                break;
            case NFA_CLASS: {
                int in = s->bits[uc];
                if (icase) {
                    if (uc >= 'A' && uc <= 'Z')
                        in |= s->bits[uc - 'A' + 'a'];
                    else if (uc >= 'a' && uc <= 'z')
                        in |= s->bits[uc - 'a' + 'A'];
                }
                if (s->negated)
                    in = !in;
                hit = (c != '\0' && in);
                break;
            }
            default:
                break;
        }

        if (hit)
            addstate(s->out1, nlist, listid, subject_start, text);
    }
}

/* Simulate the NFA starting at `text`. `subject_start` is the start of the
 * whole subject (for ^ anchor). On success, *match_end is set to the number
 * of characters consumed (offset from text). Returns 1 on match, 0 on no
 * match. */
static int nfa_simulate(NfaState *start, const char *text,
                        const char *subject_start, int icase, int *match_end)
{
    StateList clist, nlist;
    int       i = 0;
    int       best_end = -1;
    int       j;

    sl_init(&clist);
    sl_init(&nlist);

    /* Initial epsilon closure at position 0 */
    nfa_listid++;
    addstate(start, &clist, nfa_listid, subject_start, text);

    /* Check for match at position 0 (zero-length match) */
    for (j = 0; j < clist.n; j++) {
        if (clist.s[j]->type == NFA_MATCH) {
            best_end = 0;
        }
    }

    /* Process each character */
    while (clist.n > 0 && text[i] != '\0') {
        nfa_listid++;
        sl_clear(&nlist);
        step(&clist, &nlist, text[i], icase, nfa_listid, subject_start, text + i + 1);

        /* Swap lists */
        {
            StateList tmp = clist;
            clist = nlist;
            nlist = tmp;
        }
        i++;

        /* Check for match at position i */
        for (j = 0; j < clist.n; j++) {
            if (clist.s[j]->type == NFA_MATCH) {
                best_end = i;
            }
        }
    }

    sl_free(&clist);
    sl_free(&nlist);

    if (best_end >= 0) {
        if (match_end != NULL)
            *match_end = best_end;
        return 1;
    }
    return 0;
}

/* ---- public NFA search API ---- */

int nfa_search(NfaState *start, const char *line, int icase)
{
    return nfa_find(start, line, icase, NULL, NULL);
}

int nfa_find(NfaState *start, const char *line, int icase,
             const char **match_start, const char **match_end)
{
    return nfa_find_from(start, line, line, icase, match_start, match_end);
}

int nfa_find_from(NfaState *start, const char *line, const char *from, int icase,
                  const char **match_start, const char **match_end)
{
    const char *p;

    if (start == NULL || line == NULL || from == NULL)
        return 0;

    /* Leftmost: try each starting position from left to right.
     * Longest: from the first position that matches, take the furthest end. */
    for (p = from; ; p++) {
        int end;
        if (nfa_simulate(start, p, line, icase, &end)) {
            if (match_start != NULL) *match_start = p;
            if (match_end != NULL)   *match_end   = p + end;
            return 1;
        }
        if (*p == '\0')
            break;
    }
    return 0;
}

const char *nfa_match_at(NfaState *start, const char *text, int icase)
{
    int end;

    if (start == NULL || text == NULL)
        return NULL;

    if (nfa_simulate(start, text, text, icase, &end))
        return text + end;
    return NULL;
}
