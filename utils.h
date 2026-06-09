
#ifndef UTILS_H
#define UTILS_H

#include "voter.h"

typedef struct {
    char  voterID[MAX_ID_LEN];   /* The stored voter ID                   */
    int   occupied;              /* 1 = slot in use; 0 = free             */
} HashNode;

typedef struct {
    HashNode chains[HASH_SIZE][HASH_CHAIN_MAX]; /* Static 2-D chain pool */
    int duplicateCount;                    /* Running duplicate tally */
} HashTable;

/* Global hash table — declared here, defined in utils.c */
extern HashTable gHashTable;

void hashInit(HashTable *ht);

int hashInsert(HashTable *ht, const char *voterID);

int hashLookup(const HashTable *ht, const char *voterID);

/* Clear the entire hash table (for resetting the simulation) */
void hashClear(HashTable *ht);
void generateRandomName(char *out);


void generateRandomVoterID(char *out);

void getTimestampStr(char *buf, int bufSize);

void clearInputBuffer(void);

/* Prints a decorative separator line of a given character, given width */
void printSeparator(char ch, int width);

/* Prints a centred title banner */
void printBanner(const char *title);

/* Prints a coloured/bold-like label using ANSI escape codes (optional) */
void printLabel(const char *label);

#endif /* UTILS_H */
