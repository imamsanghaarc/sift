/*
 * Assignment 2 - Programming Project 11.7
 * Small airline reservation system.
 *
 * All flight data is kept in global variables. Each function works on
 * the global flight array and global flight count.
 */

#include <stdio.h>
#include <string.h>

#define MAX_FLIGHTS 50
#define FILE_NAME "flights.dat"

struct flight {
    char flight_no[16];
    char from[31];
    char to[31];
    char departure[26];
    char arrival[26];
    int first_available;
    int first_sold;
    int coach_available;
    int coach_sold;
};

struct flight flights[MAX_FLIGHTS];
int flight_count = 0;
char search_no[16];

int find_flight(void)
{
    int i;

    for (i = 0; i < flight_count; i++) {
        if (strcmp(flights[i].flight_no, search_no) == 0) {
            return i;
        }
    }

    return -1;
}

void save_flights(void)
{
    FILE *fp;
    int i;

    fp = fopen(FILE_NAME, "wb");
    if (fp == NULL) {
        printf("Could not save %s\n", FILE_NAME);
        return;
    }

    for (i = 0; i < flight_count; i++) {
        fwrite(&flights[i], sizeof(struct flight), 1, fp);
    }

    fclose(fp);
}

void add_sample_flights(void)
{
    strcpy(flights[0].flight_no, "PK101");
    strcpy(flights[0].from, "Karachi");
    strcpy(flights[0].to, "Lahore");
    strcpy(flights[0].departure, "2026-12-25 09:00");
    strcpy(flights[0].arrival, "2026-12-25 10:30");
    flights[0].first_available = 6;
    flights[0].first_sold = 4;
    flights[0].coach_available = 30;
    flights[0].coach_sold = 20;

    strcpy(flights[1].flight_no, "AI202");
    strcpy(flights[1].from, "Delhi");
    strcpy(flights[1].to, "Mumbai");
    strcpy(flights[1].departure, "2026-12-25 11:00");
    strcpy(flights[1].arrival, "2026-12-25 13:00");
    flights[1].first_available = 8;
    flights[1].first_sold = 2;
    flights[1].coach_available = 40;
    flights[1].coach_sold = 10;

    strcpy(flights[2].flight_no, "BA303");
    strcpy(flights[2].from, "London");
    strcpy(flights[2].to, "Paris");
    strcpy(flights[2].departure, "2026-12-26 08:00");
    strcpy(flights[2].arrival, "2026-12-26 10:15");
    flights[2].first_available = 4;
    flights[2].first_sold = 6;
    flights[2].coach_available = 20;
    flights[2].coach_sold = 15;

    flight_count = 3;
}

void list_flights(void)
{
    int i;

    if (flight_count == 0) {
        printf("\nNo flights in the database.\n");
        return;
    }

    printf("\n%-8s %-14s %-14s %-18s %-18s %5s %5s %5s %5s\n",
           "Flight", "From", "To", "Departure", "Arrival",
           "F.Av", "F.Sld", "C.Av", "C.Sld");
    printf("------------------------------------------------------------------------------------------------------------\n");

    for (i = 0; i < flight_count; i++) {
        printf("%-8s %-14s %-14s %-18s %-18s %5d %5d %5d %5d\n",
               flights[i].flight_no,
               flights[i].from,
               flights[i].to,
               flights[i].departure,
               flights[i].arrival,
               flights[i].first_available,
               flights[i].first_sold,
               flights[i].coach_available,
               flights[i].coach_sold);
    }
}

void create_flight(void)
{
    if (flight_count >= MAX_FLIGHTS) {
        printf("The flight database is full.\n");
        return;
    }

    printf("\nNew flight number: ");
    scanf(" %15s", search_no);

    if (find_flight() != -1) {
        printf("That flight already exists.\n");
        return;
    }

    strcpy(flights[flight_count].flight_no, search_no);

    printf("Departure city: ");
    scanf(" %30[^\n]", flights[flight_count].from);

    printf("Destination city: ");
    scanf(" %30[^\n]", flights[flight_count].to);

    printf("Departure date and time: ");
    scanf(" %25[^\n]", flights[flight_count].departure);

    printf("Arrival date and time: ");
    scanf(" %25[^\n]", flights[flight_count].arrival);

    printf("First-class seats available: ");
    scanf("%d", &flights[flight_count].first_available);

    printf("Coach seats available: ");
    scanf("%d", &flights[flight_count].coach_available);

    if (flights[flight_count].first_available < 0 ||
        flights[flight_count].coach_available < 0) {
        printf("Seat counts cannot be negative.\n");
        return;
    }

    flights[flight_count].first_sold = 0;
    flights[flight_count].coach_sold = 0;
    flight_count++;

    printf("Flight %s was created.\n", search_no);
}

void delete_flight(void)
{
    char answer;
    int index;
    int i;

    if (flight_count == 0) {
        printf("\nNo flights in the database.\n");
        return;
    }

    printf("\nFlight number to delete: ");
    scanf(" %15s", search_no);

    index = find_flight();
    if (index == -1) {
        printf("Flight not found.\n");
        return;
    }

    printf("Delete flight %s? (y/n): ", search_no);
    scanf(" %c", &answer);

    if (answer != 'y' && answer != 'Y') {
        printf("Delete cancelled.\n");
        return;
    }

    for (i = index; i < flight_count - 1; i++) {
        flights[i] = flights[i + 1];
    }
    flight_count--;

    printf("Flight %s was deleted.\n", search_no);
}

void update_flight(void)
{
    int index;

    if (flight_count == 0) {
        printf("\nNo flights in the database.\n");
        return;
    }

    printf("\nFlight number to update: ");
    scanf(" %15s", search_no);

    index = find_flight();
    if (index == -1) {
        printf("Flight not found.\n");
        return;
    }

    printf("New departure city: ");
    scanf(" %30[^\n]", flights[index].from);

    printf("New destination city: ");
    scanf(" %30[^\n]", flights[index].to);

    printf("New departure date and time: ");
    scanf(" %25[^\n]", flights[index].departure);

    printf("New arrival date and time: ");
    scanf(" %25[^\n]", flights[index].arrival);

    printf("New first-class seats available: ");
    scanf("%d", &flights[index].first_available);

    printf("New first-class seats sold: ");
    scanf("%d", &flights[index].first_sold);

    printf("New coach seats available: ");
    scanf("%d", &flights[index].coach_available);

    printf("New coach seats sold: ");
    scanf("%d", &flights[index].coach_sold);

    printf("Flight %s was updated.\n", search_no);
}

void make_reservation(void)
{
    char seat_class;
    int index;
    int seats;

    if (flight_count == 0) {
        printf("\nNo flights in the database.\n");
        return;
    }

    printf("\nFlight number for reservation: ");
    scanf(" %15s", search_no);

    index = find_flight();
    if (index == -1) {
        printf("Flight not found.\n");
        return;
    }

    printf("First-class available: %d, Coach available: %d\n",
           flights[index].first_available, flights[index].coach_available);

    printf("Seat class (F for first class, C for coach): ");
    scanf(" %c", &seat_class);

    printf("Number of seats: ");
    scanf("%d", &seats);

    if (seats <= 0) {
        printf("Number of seats must be positive.\n");
        return;
    }

    if (seat_class == 'F' || seat_class == 'f') {
        if (seats > flights[index].first_available) {
            printf("Not enough first-class seats.\n");
        } else {
            flights[index].first_available = flights[index].first_available - seats;
            flights[index].first_sold = flights[index].first_sold + seats;
            printf("Reservation confirmed for %d first-class seat(s).\n", seats);
        }
    } else if (seat_class == 'C' || seat_class == 'c') {
        if (seats > flights[index].coach_available) {
            printf("Not enough coach seats.\n");
        } else {
            flights[index].coach_available = flights[index].coach_available - seats;
            flights[index].coach_sold = flights[index].coach_sold + seats;
            printf("Reservation confirmed for %d coach seat(s).\n", seats);
        }
    } else {
        printf("Invalid seat class.\n");
    }
}

void cancel_reservation(void)
{
    char seat_class;
    int index;
    int seats;

    if (flight_count == 0) {
        printf("\nNo flights in the database.\n");
        return;
    }

    printf("\nFlight number for cancellation: ");
    scanf(" %15s", search_no);

    index = find_flight();
    if (index == -1) {
        printf("Flight not found.\n");
        return;
    }

    printf("First-class sold: %d, Coach sold: %d\n",
           flights[index].first_sold, flights[index].coach_sold);

    printf("Seat class to cancel (F for first class, C for coach): ");
    scanf(" %c", &seat_class);

    printf("Number of seats: ");
    scanf("%d", &seats);

    if (seats <= 0) {
        printf("Number of seats must be positive.\n");
        return;
    }

    if (seat_class == 'F' || seat_class == 'f') {
        if (seats > flights[index].first_sold) {
            printf("Cannot cancel more first-class seats than were sold.\n");
        } else {
            flights[index].first_sold = flights[index].first_sold - seats;
            flights[index].first_available = flights[index].first_available + seats;
            printf("Cancelled %d first-class seat(s).\n", seats);
        }
    } else if (seat_class == 'C' || seat_class == 'c') {
        if (seats > flights[index].coach_sold) {
            printf("Cannot cancel more coach seats than were sold.\n");
        } else {
            flights[index].coach_sold = flights[index].coach_sold - seats;
            flights[index].coach_available = flights[index].coach_available + seats;
            printf("Cancelled %d coach seat(s).\n", seats);
        }
    } else {
        printf("Invalid seat class.\n");
    }
}

int main(void)
{
    FILE *fp;
    int choice;

    fp = fopen(FILE_NAME, "rb");

    if (fp == NULL) {
        add_sample_flights();
        save_flights();
        printf("No data file found. Created %s with sample flights.\n", FILE_NAME);
    } else {
        flight_count = 0;
        while (flight_count < MAX_FLIGHTS) {
            if (fread(&flights[flight_count], sizeof(struct flight), 1, fp) != 1) {
                break;
            }
            flight_count++;
        }
        fclose(fp);
        printf("Loaded %d flight(s) from %s.\n", flight_count, FILE_NAME);
    }

    do {
        printf("\n========== AIRLINE RESERVATION SYSTEM ==========\n");
        printf("1. List all flights\n");
        printf("2. Create a flight\n");
        printf("3. Delete a flight\n");
        printf("4. Update a flight\n");
        printf("5. Make a reservation\n");
        printf("6. Cancel a reservation\n");
        printf("0. Save and exit\n");
        printf("Enter your choice: ");
        scanf("%d", &choice);

        if (choice == 1) {
            list_flights();
        } else if (choice == 2) {
            create_flight();
            save_flights();
        } else if (choice == 3) {
            delete_flight();
            save_flights();
        } else if (choice == 4) {
            update_flight();
            save_flights();
        } else if (choice == 5) {
            make_reservation();
            save_flights();
        } else if (choice == 6) {
            cancel_reservation();
            save_flights();
        } else if (choice == 0) {
            save_flights();
            printf("Goodbye.\n");
        } else {
            printf("Wrong choice. Enter 0 to 6.\n");
        }
    } while (choice != 0);

    return 0;
}
