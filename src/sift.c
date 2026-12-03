/*
 * Phase 3 scratch CLI: sift PATTERN TEXT
 * Validates the pattern first, then prints "match" or "no match".
 */
#include <stdio.h>

#include "regex.h"

int main(int argc, char **argv)
{
    char err[256];

    if (argc != 3) {
        fprintf(stderr, "Usage: sift PATTERN TEXT\n");
        return 2;
    }

    if (!regex_check(argv[1], err, sizeof err)) {
        fprintf(stderr, "sift: %s\n", err);
        return 2;
    }

    printf("%s\n", regex_match(argv[1], argv[2]) ? "match" : "no match");
    return 0;
}
