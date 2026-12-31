/*
 * Assignment 1 - Programming Project 8.9
 * Reads names from names_input.txt, stores surname, first name, and
 * middle initial in global arrays, and writes them in aligned columns
 * to names_output.txt.
 */

#include <stdio.h>
#include <string.h>

#define MAX_NAMES 100
#define SURNAME_SIZE 16
#define FIRST_SIZE 11
#define LINE_SIZE 100

char surnames[MAX_NAMES][SURNAME_SIZE];
char first_names[MAX_NAMES][FIRST_SIZE];
char middle_initials[MAX_NAMES][2];
char line[LINE_SIZE];
int name_count = 0;

void read_names(void)
{
    FILE *in;
    int i;
    int j;
    int len;
    int comma;

    in = fopen("names_input.txt", "r");

    if (in == NULL) {
        in = fopen("names_input.txt", "w");
        if (in == NULL) {
            printf("Could not create names_input.txt\n");
            return;
        }

        fprintf(in, "Hartman-Montgomery, Jane R.\n");
        fprintf(in, "Doe, J. D.\n");
        fclose(in);

        printf("Created sample input file: names_input.txt\n\n");
        in = fopen("names_input.txt", "r");
        if (in == NULL) {
            printf("Could not open names_input.txt\n");
            return;
        }
    }

    while (name_count < MAX_NAMES && fgets(line, LINE_SIZE, in) != NULL) {
        /* Remove the newline at the end of the line. */
        len = strlen(line);
        if (len > 0 && line[len - 1] == '\n') {
            line[len - 1] = '\0';
        }

        if (line[0] == '\0') {
            continue;
        }

        /* Find the comma that follows the surname. */
        comma = -1;
        for (i = 0; line[i] != '\0'; i++) {
            if (line[i] == ',') {
                comma = i;
                break;
            }
        }

        if (comma == -1) {
            continue;
        }

        /* Copy the surname, keeping at most 15 characters. */
        j = 0;
        for (i = 0; i < comma; i++) {
            if (line[i] != ' ' && j < 15) {
                surnames[name_count][j] = line[i];
                j++;
            }
        }
        surnames[name_count][j] = '\0';

        /* Skip spaces after the comma. */
        i = comma + 1;
        while (line[i] == ' ') {
            i++;
        }

        /* Copy the first name without periods, at most 10 characters. */
        j = 0;
        while (line[i] != '\0' && line[i] != ' ') {
            if (line[i] != '.' && j < 10) {
                first_names[name_count][j] = line[i];
                j++;
            }
            i++;
        }
        first_names[name_count][j] = '\0';

        /* Skip spaces before the middle initial. */
        while (line[i] == ' ') {
            i++;
        }

        /* Store one middle-initial letter, but do not store the period. */
        middle_initials[name_count][0] = '\0';
        while (line[i] != '\0' && line[i] != ' ') {
            if (line[i] != '.') {
                middle_initials[name_count][0] = line[i];
                middle_initials[name_count][1] = '\0';
                break;
            }
            i++;
        }

        name_count++;
    }

    fclose(in);
}

void write_names(void)
{
    FILE *out;
    int i;

    out = fopen("names_output.txt", "w");
    if (out == NULL) {
        printf("Could not create names_output.txt\n");
        return;
    }

    for (i = 0; i < name_count; i++) {
        fprintf(out, "%-20s%-9s%s\n",
                surnames[i], first_names[i], middle_initials[i]);
    }

    fclose(out);

    printf("Wrote %d name(s) to names_output.txt:\n\n", name_count);
    for (i = 0; i < name_count; i++) {
        printf("%-20s%-9s%s\n",
               surnames[i], first_names[i], middle_initials[i]);
    }
}

int main(void)
{
    read_names();
    write_names();
    return 0;
}
