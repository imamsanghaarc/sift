/*
 * Assignment 1 - Programming Project 8.5
 * Forms plural nouns from global arrays using the three rules.
 */

#include <stdio.h>
#include <string.h>

#define MAX_NOUNS 9
#define WORD_SIZE 30

char nouns[MAX_NOUNS][WORD_SIZE] = {
    "chair", "dairy", "boss", "circus", "fly",
    "dog", "church", "clue", "dish"
};
char plurals[MAX_NOUNS][WORD_SIZE];

void make_plural(int n)
{
    int len;

    strcpy(plurals[n], nouns[n]);
    len = strlen(nouns[n]);

    if (nouns[n][len - 1] == 'y') {
        plurals[n][len - 1] = '\0';
        strcat(plurals[n], "ies");
    } else if (nouns[n][len - 1] == 's' ||
               (len >= 2 && nouns[n][len - 2] == 'c' &&
                nouns[n][len - 1] == 'h') ||
               (len >= 2 && nouns[n][len - 2] == 's' &&
                nouns[n][len - 1] == 'h')) {
        strcat(plurals[n], "es");
    } else {
        strcat(plurals[n], "s");
    }
}

int main(void)
{
    int i;

    printf("Noun       Plural\n");
    printf("----------------------\n");

    for (i = 0; i < MAX_NOUNS; i++) {
        make_plural(i);
        printf("%-10s %s\n", nouns[i], plurals[i]);
    }

    return 0;
}
