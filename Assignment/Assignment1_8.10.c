/*
 * Assignment 1 - Programming Project 8.10
 * ACLS drug information program.
 *
 * Loads drug names and instructions from acls_drugs.txt, changes
 * semicolons in the instructions to new lines, and lets the user look
 * up a drug by entering its first three letters.
 */

#include <stdio.h>
#include <string.h>

#define MAX_DRUGS 20
#define NAME_SIZE 30
#define DOSE_SIZE 121
#define LINE_SIZE 300
#define DATA_FILE "acls_drugs.txt"

char drug_names[MAX_DRUGS][NAME_SIZE];
char drug_doses[MAX_DRUGS][DOSE_SIZE];
int drug_count = 0;

void create_data_file(void)
{
    FILE *fp;

    fp = fopen(DATA_FILE, "w");
    if (fp == NULL) {
        return;
    }

    fprintf(fp, "amiodarone Dose 1: 300 mg IV push;Dose 2: 150 mg IV push;Infusion 1: 1 mg/min for 6 hrs; Infusion 2: 0.5 mg/min for 18 hrs;\n");
    fprintf(fp, "adenosine Dose 1: 6 mg rapid IV push;Dose 2: 12 mg rapid IV push;\n");
    fprintf(fp, "atropine 0.5 mg IV push every 3-5 min;max 3 mg;\n");
    fprintf(fp, "dopamine Infusion 2-10 mcg/kg/min;\n");
    fprintf(fp, "epinephrine 1 mg IV push every 3-5 min;Infusion: 2-10 mcg/min\n");
    fprintf(fp, "magnesium Infusion: 1-2g over 5 to 20 min;\n");
    fprintf(fp, "vasopressin 40 units IV push;\n");

    fclose(fp);
}

void load_drugs(void)
{
    FILE *fp;
    char line[LINE_SIZE];
    int i;
    int j;

    fp = fopen(DATA_FILE, "r");

    if (fp == NULL) {
        create_data_file();
        fp = fopen(DATA_FILE, "r");
        if (fp == NULL) {
            return;
        }
        printf("Created sample data file: %s\n\n", DATA_FILE);
    }

    while (drug_count < MAX_DRUGS &&
           fscanf(fp, "%29s", drug_names[drug_count]) == 1) {
        /* Read the rest of the line, including the instructions. */
        fgets(line, LINE_SIZE, fp);

        i = 0;
        while (line[i] == ' ' || line[i] == '\t') {
            i++;
        }

        j = 0;
        while (line[i] != '\0' && line[i] != '\n' &&
               line[i] != '\r' && j < 120) {
            if (line[i] == ';') {
                drug_doses[drug_count][j] = '\n';
                j++;
                i++;

                /* Skip spaces after a semicolon. */
                while (line[i] == ' ' || line[i] == '\t') {
                    i++;
                }
            } else {
                drug_doses[drug_count][j] = line[i];
                j++;
                i++;
            }
        }

        /* Remove the last newline. */
        while (j > 0 && drug_doses[drug_count][j - 1] == '\n') {
            j--;
        }
        drug_doses[drug_count][j] = '\0';

        drug_count++;
    }

    fclose(fp);
}

int main(void)
{
    char search[20];
    int i;
    int found;

    load_drugs();

    if (drug_count == 0) {
        printf("Could not load drug data.\n");
        return 1;
    }

    printf("ACLS Drug Information\n");
    printf("Loaded %d drug(s) from %s.\n\n", drug_count, DATA_FILE);
    printf("Available drugs:\n");

    for (i = 0; i < drug_count; i++) {
        printf("  %.3s - %s\n", drug_names[i], drug_names[i]);
    }

    while (1) {
        printf("\nEnter first three letters of a drug (or q to quit): ");

        if (scanf("%19s", search) != 1) {
            break;
        }

        if (search[0] == 'q' || search[0] == 'Q') {
            break;
        }

        /* Change uppercase letters to lowercase. */
        for (i = 0; i < 3 && search[i] != '\0'; i++) {
            if (search[i] >= 'A' && search[i] <= 'Z') {
                search[i] = search[i] - 'A' + 'a';
            }
        }

        found = 0;
        for (i = 0; i < drug_count; i++) {
            if (strncmp(drug_names[i], search, 3) == 0) {
                printf("\n%s\n%s\n", drug_names[i], drug_doses[i]);
                found = 1;
                break;
            }
        }

        if (found == 0) {
            printf("No drug found for \"%s\".\n", search);
        }
    }

    printf("Goodbye.\n");
    return 0;
}
