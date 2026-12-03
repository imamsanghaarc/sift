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
    unsigned char  bits[256];       /* N_CLASS: bits[c] != 0 means in   */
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
typedef struct Regex Regex;

/*
 * Compile `pattern` into an AST.
 * Returns NULL on a malformed pattern or out of memory, and (when errbuf is
 * non-NULL) writes a human-readable message to it.
 */
Regex *regex_compile(const char *pattern, char *errbuf, int errlen);

/* Free a compiled pattern. Safe to call with NULL. */
void regex_free(Regex *re);

/* Read-only access to the parsed tree. */
const Node *regex_root(const Regex *re);

#endif /* REGEX_H */
