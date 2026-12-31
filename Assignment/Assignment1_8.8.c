/*
 * Assignment 1 - Programming Project 8.8
 * Finds the longest common suffix of two global words and stores it
 * in the output parameter result.
 */

#include <stdio.h>
#include <string.h>

#define WORD_SIZE 50

char word1[WORD_SIZE];
char word2[WORD_SIZE];
char suffix[WORD_SIZE];

/* result is the output parameter. */
void find_suffix(char result[])
{
    char temp[WORD_SIZE];
    int i;
    int j;
    int count;
    int k;

    i = strlen(word1) - 1;
    j = strlen(word2) - 1;
    count = 0;

    /* Compare from the last character backwards. */
    while (i >= 0 && j >= 0 && word1[i] == word2[j]) {
        temp[count] = word1[i];
        count++;
        i--;
        j--;
    }

    /* Reverse the matching letters into the result. */
    for (k = 0; k < count; k++) {
        result[k] = temp[count - 1 - k];
    }
    result[count] = '\0';
}

int main(void)
{
    char first_words[3][WORD_SIZE] = {
        "procrastination", "globally", "gloves"
    };
    char second_words[3][WORD_SIZE] = {
        "destination", "internally", "dove"
    };
    int i;

    for (i = 0; i < 3; i++) {
        strcpy(word1, first_words[i]);
        strcpy(word2, second_words[i]);

        find_suffix(suffix);

        printf("\"%s\" and \"%s\" -> \"%s\"\n",
               word1, word2, suffix);
    }

    return 0;
}
