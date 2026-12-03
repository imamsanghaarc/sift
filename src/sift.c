/*
 * Phase 1 scratch CLI: sift PATTERN TEXT
 * Prints "match" or "no match".
 * Phase 6 will replace this with the real file-searching CLI.
 */
#include <stdio.h>

#include "regex.h"

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "Usage: sift PATTERN TEXT\n");
        return 2;
    }

    printf("%s\n", regex_match(argv[1], argv[2]) ? "match" : "no match");
    return 0;
}
