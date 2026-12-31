/*
 * Assignment 1 - Programming Project 8.6
 * Stores names and ages in global parallel arrays and sorts them
 * alphabetically by name.
 */

#include <stdio.h>
#include <string.h>

#define NUM_PEOPLE 6
#define NAME_SIZE 30

char names[NUM_PEOPLE][NAME_SIZE] = {
    "Ryan, Elizabeth",
    "McIntyre, Osborne",
    "DuMond, Kristin",
    "Larson, Lois",
    "Thorpe, Trinity",
    "Ruiz, Pedro"
};
int ages[NUM_PEOPLE] = {62, 84, 18, 42, 15, 35};

void print_list(void)
{
    int i;

    for (i = 0; i < NUM_PEOPLE; i++) {
        printf("    %-20s %3d\n", names[i], ages[i]);
    }
}

void sort_list(void)
{
    int i;
    int j;
    int temp_age;
    char temp_name[NAME_SIZE];

    for (i = 0; i < NUM_PEOPLE - 1; i++) {
        for (j = 0; j < NUM_PEOPLE - 1 - i; j++) {
            if (strcmp(names[j], names[j + 1]) > 0) {
                strcpy(temp_name, names[j]);
                strcpy(names[j], names[j + 1]);
                strcpy(names[j + 1], temp_name);

                temp_age = ages[j];
                ages[j] = ages[j + 1];
                ages[j + 1] = temp_age;
            }
        }
    }
}

int main(void)
{
    printf("Original list\n");
    printf("-----------------------------\n");
    print_list();

    sort_list();

    printf("\nAlphabetized list\n");
    printf("-----------------------------\n");
    print_list();

    return 0;
}
