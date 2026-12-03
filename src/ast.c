/*
 * Phase 4 - AST constructors, printer, and destructor.
 *
 * The tree is the contract between the parser (src/parse.c) and the matcher
 * that arrives in Phase 5. Every constructor takes ownership of its children:
 * on allocation failure it frees them and returns NULL.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "regex.h"

/* ---------- constructors ---------- */

static Node *node_new(NodeType type)
{
    Node *n = calloc(1, sizeof *n);

    if (n != NULL)
        n->type = type;
    return n;
}

Node *node_empty(void)
{
    return node_new(N_EMPTY);
}

Node *node_char(char c)
{
    Node *n = node_new(N_CHAR);

    if (n != NULL)
        n->ch = c;
    return n;
}

Node *node_any(void)
{
    return node_new(N_ANY);
}

Node *node_bol(void)
{
    return node_new(N_BOL);
}

Node *node_eol(void)
{
    return node_new(N_EOL);
}

Node *node_class(const unsigned char bits[256])
{
    Node *n = node_new(N_CLASS);

    if (n != NULL)
        memcpy(n->bits, bits, 256);
    return n;
}

Node *node_cat(Node *a, Node *b)
{
    Node *n;

    if (a == NULL) return b;            /* empty concatenation operand */
    if (b == NULL) return a;

    n = node_new(N_CAT);
    if (n == NULL) {
        ast_free(a);
        ast_free(b);
        return NULL;
    }
    n->left  = a;
    n->right = b;
    return n;
}

Node *node_alt(Node *a, Node *b)
{
    Node *n;

    if (a == NULL) return b;
    if (b == NULL) return a;

    n = node_new(N_ALT);
    if (n == NULL) {
        ast_free(a);
        ast_free(b);
        return NULL;
    }
    n->left  = a;
    n->right = b;
    return n;
}

static Node *node_unary(NodeType type, Node *a)
{
    Node *n;

    if (a == NULL)                      /* quantify an empty expression */
        return NULL;

    n = node_new(type);
    if (n == NULL) {
        ast_free(a);
        return NULL;
    }
    n->left = a;
    return n;
}

Node *node_star(Node *a) { return node_unary(N_STAR, a); }
Node *node_plus(Node *a) { return node_unary(N_PLUS, a); }
Node *node_opt(Node *a)  { return node_unary(N_OPT,  a); }

/* ---------- destructor ---------- */

void ast_free(Node *n)
{
    if (n == NULL)
        return;
    ast_free(n->left);
    ast_free(n->right);
    free(n);
}

/* ---------- growable string buffer ---------- */

typedef struct {
    char  *data;
    size_t len;
    size_t cap;
} Buf;

static int buf_reserve(Buf *b, size_t extra)
{
    size_t need = b->len + extra + 1;
    size_t cap;
    char  *p;

    if (need <= b->cap)
        return 1;

    cap = b->cap ? b->cap : 128;
    while (cap < need)
        cap *= 2;

    p = realloc(b->data, cap);
    if (p == NULL)
        return 0;
    b->data = p;
    b->cap  = cap;
    return 1;
}

static int buf_puts(Buf *b, const char *s)
{
    size_t n = strlen(s);

    if (!buf_reserve(b, n))
        return 0;
    memcpy(b->data + b->len, s, n);
    b->len += n;
    b->data[b->len] = '\0';
    return 1;
}

static int buf_printf(Buf *b, const char *fmt, ...)
{
    va_list ap;
    va_list ap2;
    int     n;

    va_start(ap, fmt);
    va_copy(ap2, ap);
    n = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);

    if (n < 0 || !buf_reserve(b, (size_t)n)) {
        va_end(ap2);
        return 0;
    }

    vsnprintf(b->data + b->len, b->cap - b->len, fmt, ap2);
    va_end(ap2);
    b->len += (size_t)n;
    return 1;
}

static int buf_indent(Buf *b, int depth)
{
    int i;

    for (i = 0; i < depth; i++) {
        if (!buf_puts(b, "  "))
            return 0;
    }
    return 1;
}

/* ---------- printer ---------- */

static void char_repr(unsigned char c, char out[8])
{
    switch (c) {
        case '\n': strcpy(out, "\\n");  break;
        case '\t': strcpy(out, "\\t");  break;
        case '\r': strcpy(out, "\\r");  break;
        case '\\': strcpy(out, "\\\\"); break;
        default:
            if (c >= 32 && c < 127) {
                out[0] = (char)c;
                out[1] = '\0';
            } else {
                sprintf(out, "\\x%02x", c);
            }
            break;
    }
}

static int print_node(Buf *b, const Node *n, int depth)
{
    char repr[8];

    if (!buf_indent(b, depth))
        return 0;

    if (n == NULL)
        return buf_puts(b, "EMPTY\n");

    switch (n->type) {
        case N_EMPTY:
            return buf_puts(b, "EMPTY\n");
        case N_CHAR:
            char_repr((unsigned char)n->ch, repr);
            return buf_printf(b, "CHAR %s\n", repr);
        case N_ANY:
            return buf_puts(b, "ANY\n");
        case N_BOL:
            return buf_puts(b, "BOL\n");
        case N_EOL:
            return buf_puts(b, "EOL\n");
        case N_CLASS:
            return buf_puts(b, "CLASS\n");
        case N_CAT:
        case N_ALT:
            if (!buf_puts(b, n->type == N_CAT ? "CAT\n" : "ALT\n"))
                return 0;
            if (!print_node(b, n->left, depth + 1))
                return 0;
            return print_node(b, n->right, depth + 1);
        case N_STAR:
        case N_PLUS:
        case N_OPT: {
            const char *label = n->type == N_STAR ? "STAR\n" :
                                n->type == N_PLUS ? "PLUS\n" : "OPT\n";
            if (!buf_puts(b, label))
                return 0;
            return print_node(b, n->left, depth + 1);
        }
    }
    return buf_puts(b, "?\n");
}

char *ast_to_string(const Node *n)
{
    Buf b;

    b.data = NULL;
    b.len  = 0;
    b.cap  = 0;

    if (!print_node(&b, n, 0)) {
        free(b.data);
        return NULL;
    }
    if (b.data == NULL) {               /* cannot happen, but be safe */
        b.data = malloc(1);
        if (b.data != NULL)
            b.data[0] = '\0';
    }
    return b.data;
}

void ast_print_to(FILE *out, const Node *n, int depth)
{
    Buf b;

    b.data = NULL;
    b.len  = 0;
    b.cap  = 0;

    if (print_node(&b, n, depth))
        fputs(b.data, out);
    free(b.data);
}

void ast_print(const Node *n, int depth)
{
    ast_print_to(stdout, n, depth);
}
