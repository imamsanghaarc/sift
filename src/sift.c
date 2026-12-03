/*
 * Phase 4 scratch CLI.
 *
 *   sift PATTERN TEXT     validate + match (legacy pointer matcher)
 *   sift --ast PATTERN    compile and print the AST (Phase 4 parser)
 *
 * Phase 6 replaces this with the real file-searching CLI.
 */
#include <stdio.h>
#include <string.h>

#include "regex.h"

static int run_ast(const char *pattern)
{
    char   err[256];
    Regex *re = regex_compile(pattern, err, sizeof err);

    if (re == NULL) {
        fprintf(stderr, "sift: %s\n", err);
        return 2;
    }

    ast_print(regex_root(re), 0);
    regex_free(re);
    return 0;
}

int main(int argc, char **argv)
{
    char err[256];

    if (argc == 3 && strcmp(argv[1], "--ast") == 0)
        return run_ast(argv[2]);

    if (argc != 3) {
        fprintf(stderr, "Usage: sift PATTERN TEXT\n"
                        "       sift --ast PATTERN\n");
        return 2;
    }

    if (!regex_check(argv[1], err, sizeof err)) {
        fprintf(stderr, "sift: %s\n", err);
        return 2;
    }

    printf("%s\n", regex_match(argv[1], argv[2]) ? "match" : "no match");
    return 0;
}
