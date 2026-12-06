#ifndef REGEX_H
#define REGEX_H

#include <stddef.h>
#include <stdio.h>

/* ==========================================================================
 * Legacy Phase 1-3 pointer matcher.
 *
 * Kept working while the parser/AST pipeline is built in Phase 4. Phase 5
 * replaces these calls inside the CLI with the AST matcher.
 * ========================================================================== */

/* Returns 1 if `pattern` matches somewhere in `text`, else 0. */
int regex_match(const char *pattern, const char *text);

/* Validate a Phase 1-3 pattern. Returns 1 if well-formed, 0 otherwise. */
int regex_check(const char *pattern, char *errbuf, size_t errlen);

/* ==========================================================================
 * Phase 4: AST + recursive-descent parser.
 * ========================================================================== */

typedef enum {
    N_EMPTY,    /* matches the empty string                 */
    N_CHAR,     /* one literal character                    */
    N_ANY,      /* '.' - any character except '\n'          */
    N_BOL,      /* '^' - beginning of line (zero width)     */
    N_EOL,      /* '$' - end of line (zero width)           */
    N_CLASS,    /* a character class                        */
    N_CAT,      /* concatenation:  left then right          */
    N_ALT,      /* alternation:    left or right            */
    N_STAR,     /* left*                                    */
    N_PLUS,     /* left+                                    */
    N_OPT       /* left?                                    */
} NodeType;

typedef struct Node {
    NodeType       type;
    char           ch;              /* N_CHAR                          */
    unsigned char  bits[256];       /* N_CLASS: positive membership     */
    unsigned char  negated;         /* N_CLASS: 1 if it was [^...]      */
    struct Node   *left;
    struct Node   *right;
} Node;

/* ---- constructors (take ownership of their children) --------------------- */
Node *node_empty(void);
Node *node_char(char c);
Node *node_any(void);
Node *node_bol(void);
Node *node_eol(void);
Node *node_class(const unsigned char bits[256]);
Node *node_cat(Node *a, Node *b);   /* NULL operand means "empty"      */
Node *node_alt(Node *a, Node *b);   /* NULL operand means "empty"      */
Node *node_star(Node *a);
Node *node_plus(Node *a);
Node *node_opt(Node *a);

/* ---- tree lifetime and debugging ---------------------------------------- */
void  ast_free(Node *n);
void  ast_print_to(FILE *out, const Node *n, int depth);
void  ast_print(const Node *n, int depth);
char *ast_to_string(const Node *n);   /* caller frees; NULL on OOM */

/* ---- compiled pattern (opaque) ------------------------------------------ */

struct NfaState;               /* defined in nfa.h */
typedef struct Regex Regex;

/* Compile flags for regex_compile_ex. */
#define REGEX_ICASE 1   /* ASCII case-insensitive matching */

/*
 * Compile `pattern` into an AST.
 * Returns NULL on a malformed pattern or out of memory, and (when errbuf is
 * non-NULL) writes a human-readable message to it.
 */
Regex *regex_compile(const char *pattern, char *errbuf, int errlen);

/* Same, with explicit flags (REGEX_ICASE). */
Regex *regex_compile_ex(const char *pattern, int flags,
                        char *errbuf, int errlen);

/* Free a compiled pattern. Safe to call with NULL. */
void regex_free(Regex *re);

/* Read-only access to the parsed tree. */
const Node *regex_root(const Regex *re);

/* 1 if the pattern was compiled with REGEX_ICASE. */
int regex_is_icase(const Regex *re);

/* ==========================================================================
 * Phase 5: AST matcher (leftmost-longest, greedy).
 * ========================================================================== */

/*
 * Returns 1 if `line` contains a match anywhere, else 0.
 * `^` and `$` are line anchors relative to the start of `line`.
 */
int regex_search(const Regex *re, const char *line);

/*
 * Find the leftmost-longest match in `line`.
 * On success returns 1 and sets *match_start / *match_end to the half-open
 * byte range [start, end). Either output pointer may be NULL.
 * A zero-length match is allowed (start == end).
 */
int regex_find(const Regex *re, const char *line,
               const char **match_start, const char **match_end);

/*
 * Like regex_find, but starts searching at `from` while keeping `line` as the
 * subject start for '^' / '$'. Used by the CLI's -o loop.
 */
int regex_find_from(const Regex *re, const char *line, const char *from,
                    const char **match_start, const char **match_end);

/*
 * Match at exactly `text` (treating `text` as the subject start) and return
 * the end of the longest match, or NULL if there is no match.
 */
const char *regex_match_at(const Regex *re, const char *text);

/* ---- Phase 8: Thompson NFA accessors ------------------------------------ */

/* 1 if the compiled Regex carries an NFA start state. */
int regex_has_nfa(const Regex *re);

/* Return the NFA start state (NULL if none). */
struct NfaState *regex_nfa_get(const Regex *re);

#endif /* REGEX_H */
