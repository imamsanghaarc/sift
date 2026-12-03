/*
 * Phase 5 scratch CLI.
 *
 *   sift PATTERN TEXT      leftmost-longest search (AST matcher)
 *   sift -o PATTERN TEXT   print only the matched text, one per line
 *   sift --ast PATTERN     compile and print the AST
 *
 * Exit status: 0 = match found, 1 = no match, 2 = usage/pattern error.
 * Phase 6 turns this into the real file-searching grep clone.
 */
#include <stdio.h>
#include <string.h>

#include "regex.h"

static void usage(void)
{
    fprintf(stderr, "Usage: sift PATTERN TEXT\n"
                    "       sift -o PATTERN TEXT\n"
                    "       sift --ast PATTERN\n");
}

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

static void print_slice(const char *start, const char *end)
{
    fwrite(start, 1, (size_t)(end - start), stdout);
    fputc('\n', stdout);
}

int main(int argc, char **argv)
{
    const char *pattern;
    const char *text;
    char        err[256];
    Regex      *re;
    int         only_matching = 0;
    int         found = 0;

    if (argc == 3 && strcmp(argv[1], "--ast") == 0)
        return run_ast(argv[2]);

    if (argc == 4 && strcmp(argv[1], "-o") == 0) {
        only_matching = 1;
        pattern = argv[2];
        text    = argv[3];
    } else if (argc == 3) {
        pattern = argv[1];
        text    = argv[2];
    } else {
        usage();
        return 2;
    }

    re = regex_compile(pattern, err, sizeof err);
    if (re == NULL) {
        fprintf(stderr, "sift: %s\n", err);
        return 2;
    }

    if (only_matching) {
        const char *pos = text;

        for (;;) {
            const char *ms;
            const char *me;

            if (!regex_find_from(re, text, pos, &ms, &me))
                break;

            if (me > ms) {
                print_slice(ms, me);
                found = 1;
                pos = me;
            } else {
                /* Zero-length match: advance one byte to avoid a loop. */
                if (*ms == '\0')
                    break;
                pos = ms + 1;
            }
        }
    } else {
        found = regex_search(re, text);
        printf("%s\n", found ? "match" : "no match");
    }

    regex_free(re);
    return found ? 0 : 1;
}
