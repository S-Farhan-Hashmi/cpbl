
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "utils.h"

HashTable gHashTable;

static const char *FIRST_NAMES[] = {
    "Arjun", "Priya", "Ravi", "Sunita", "Mohammed",
    "Lakshmi", "Vikram", "Anjali", "Suresh", "Meena",
    "Rohit", "Deepa",  "Nikhil", "Kavya",  "Aditya",
    "Pooja", "Rahul",  "Smita",  "Vijay",  "Nandini",
    "Karan", "Shreya", "Sanjay", "Geeta",  "Amit",
    "Divya", "Tarun",  "Rekha",  "Harish", "Usha"
};

static const char *LAST_NAMES[] = {
    "Sharma",    "Patel",    "Kumar",   "Singh",    "Rao",
    "Nair",      "Reddy",    "Gupta",   "Mehta",    "Joshi",
    "Iyer",      "Pillai",   "Mishra",  "Chopra",   "Verma",
    "Malhotra",  "Das",      "Bose",    "Yadav",    "Tiwari",
    "Pandey",    "Shah",     "Saxena",  "Kapoor",   "Sinha",
    "Banerjee",  "Ghosh",    "Chatterjee","Mukherjee","Desai"
};

#define FIRST_NAME_COUNT 30
#define LAST_NAME_COUNT  30

void hashInit(HashTable *ht) {
    int i, j;
    for (i = 0; i < HASH_SIZE; i++) {
        for (j = 0; j < HASH_CHAIN_MAX; j++) {
            ht->chains[i][j].occupied = 0;
            ht->chains[i][j].voterID[0] = '\0';
        }
    }
    ht->duplicateCount = 0;
}

static unsigned int computeHash(const char *voterID) {
    unsigned int h = 0;
    int i;
    for (i = 0; voterID[i] != '\0'; i++) {
        h = (h * 31 + (unsigned char)voterID[i]) % HASH_SIZE;
    }
    return h;
}

int hashLookup(const HashTable *ht, const char *voterID) {
    unsigned int bucket = computeHash(voterID);
    int j;

    for (j = 0; j < HASH_CHAIN_MAX; j++) {
        if (ht->chains[bucket][j].occupied &&
            strcmp(ht->chains[bucket][j].voterID, voterID) == 0) {
            return TRUE;  /* DUPLICATE FOUND */
        }
    }
    return FALSE;  /* Not found — new voter */
}

int hashInsert(HashTable *ht, const char *voterID) {
    unsigned int bucket = computeHash(voterID);
    int j;

    for (j = 0; j < HASH_CHAIN_MAX; j++) {
        if (!ht->chains[bucket][j].occupied) {
            strncpy(ht->chains[bucket][j].voterID, voterID, MAX_ID_LEN - 1);
            ht->chains[bucket][j].voterID[MAX_ID_LEN - 1] = '\0';
            ht->chains[bucket][j].occupied = 1;
            return TRUE;
        }
    }

    /* Extremely rare with HASH_SIZE=1009 and HASH_CHAIN_MAX=10 */
    return FALSE; /* Chain overflow — could not insert */
}

void hashClear(HashTable *ht) {
    hashInit(ht); /* Re-initialise is equivalent to clearing */
}

void generateRandomName(char *out) {
    int fi = rand() % FIRST_NAME_COUNT;
    int li = rand() % LAST_NAME_COUNT;
    snprintf(out, MAX_NAME_LEN, "%s %s", FIRST_NAMES[fi], LAST_NAMES[li]);
}

void generateRandomVoterID(char *out) {
    int num = rand() % 900000 + 100000; /* range 100000 – 999999 */
    snprintf(out, MAX_ID_LEN, "VT%06d", num);
}

void getTimestampStr(char *buf, int bufSize) {
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    strftime(buf, (size_t)bufSize, "%Y-%m-%d %H:%M:%S", tm_info);
}

void clearInputBuffer(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF) {
        /* discard */ ;
    }
}

void printSeparator(char ch, int width) {
    int i;
    for (i = 0; i < width; i++) putchar(ch);
    putchar('\n');
}

void printBanner(const char *title) {
    int width   = 60;
    int titleLen = (int)strlen(title);
    int pad     = (width - titleLen) / 2;
    int i;

    printf("\n");
    printSeparator('=', width);
    for (i = 0; i < pad; i++) putchar(' ');
    printf("%s\n", title);
    printSeparator('=', width);
}

void printLabel(const char *label) {
    printf("\n--- %s ---\n", label);
}
