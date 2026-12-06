#ifndef NFA_H
#define NFA_H

#include "regex.h"

/*
 * Phase 8 - Thompson NFA (linear-time engine).
 *
 * Builds an NFA from the AST using Thompson construction and simulates it
 * in O(n * m) time. Replaces the exponential backtracking matcher for
 * pathological cases like (a+)+$ on aaaa...b.
 *
 * The CLI and parser are unchanged; only the matching engine is swapped.
 */

/* ---- NFA state (fully defined here; regex.h forward-declares it) ---- */

typedef enum {
    NFA_CHAR,      /* match literal character */
    NFA_ANY,       /* match any char except \n */
    NFA_CLASS,     /* match character class */
    NFA_BOL,       /* ^ - start of line (zero width) */
    NFA_EOL,       /* $ - end of line (zero width) */
    NFA_SPLIT,     /* epsilon: out1 | out2 */
    NFA_EMPTY,     /* epsilon: follow out1 (zero width) */
    NFA_MATCH      /* accepting state */
} NfaType;

typedef struct NfaState {
    NfaType        type;
    char           ch;              /* NFA_CHAR */
    unsigned char  bits[256];       /* NFA_CLASS */
    int            negated;         /* NFA_CLASS */
    struct NfaState *out1;
    struct NfaState *out2;
    int            lastlist;        /* simulation dedup */
} NfaState;

/* ---- build / free ---- */

/* Build an NFA from an AST root. Returns the start state, or NULL on OOM. */
NfaState *nfa_build(const Node *root);

/* Free every state allocated for the NFA. */
void nfa_free(NfaState *start);

/* ---- NFA-based search (same semantics as search.c backtracking versions) ---- */

int  nfa_search(NfaState *start, const char *line, int icase);

int  nfa_find(NfaState *start, const char *line, int icase,
              const char **match_start, const char **match_end);

int  nfa_find_from(NfaState *start, const char *line, const char *from, int icase,
                   const char **match_start, const char **match_end);

const char *nfa_match_at(NfaState *start, const char *text, int icase);

#endif /* NFA_H */
