/*
 * Assignment 1 - Programming Project 8.7
 * Reads lines and prints the words of each line in reverse order.
 * On Windows, press Ctrl+Z and then Enter to finish.
 */

#include <stdio.h>
#include <string.h>

#define LINE_SIZE 200
#define MAX_WORDS 50
#define WORD_SIZE 30

char line[LINE_SIZE];
char words[MAX_WORDS][WORD_SIZE];
int word_count;

void print_reversed_words(void)
{
    int i;
    int j;

    word_count = 0;
    i = 0;

    while (line[i] != '\0' && word_count < MAX_WORDS) {
        while (line[i] == ' ') {
            i++;
        }

        if (line[i] == '\0') {
            break;
        }

        j = 0;
        while (line[i] != '\0' && line[i] != ' ') {
            if (j < WORD_SIZE - 1) {
                words[word_count][j] = line[i];
                j++;
            }
            i++;
        }
        words[word_count][j] = '\0';
        word_count++;
    }

    printf("Reversed:");

    for (i = word_count - 1; i >= 0; i--) {
        printf(" %s", words[i]);
    }

    printf("\n");
}

int main(void)
{
    int len;

    printf("Enter lines of text (Ctrl+Z then Enter to finish):\n");

    while (fgets(line, LINE_SIZE, stdin) != NULL) {
        len = strlen(line);

        if (len > 0 && line[len - 1] == '\n') {
            line[len - 1] = '\0';
        }

        printf("Input: %s\n", line);
        print_reversed_words();
    }

    return 0;
}
