/*
 * ============================================================
 *  utils.c  —  Utilities, Hash Table & Helper Functions
 *  AUTO ELECTION BOOTH QUEUE MANAGER
 * ============================================================
 *
 *  Implements the hash table, random name/ID generation,
 *  timestamp helpers, and console formatting functions.
 *
 *  DSA: HASH TABLE — Polynomial Rolling Hash + Static Chaining
 *
 *  Hash function:
 *    h = 0
 *    for i, c in enumerate(voterID):
 *        h = (h * 31 + c) % HASH_SIZE
 *
 *  31 is a prime multiplier — reduces collision rate when IDs
 *  share common prefixes (like "VT00..." vs "VT01...").
 * ============================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "utils.h"

/* ──────────────────────────────────────────────────────────
   GLOBAL HASH TABLE INSTANCE
   Declared extern in utils.h; defined here.
   Every module that includes utils.h shares this table.
   ────────────────────────────────────────────────────────── */
HashTable gHashTable;

/* ──────────────────────────────────────────────────────────
   NAME POOLS for random generation
   Two arrays: first names and last names.
   generateRandomName() picks one from each.
   ────────────────────────────────────────────────────────── */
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

/* ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
   HASH TABLE FUNCTIONS
   ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━ */

/* ──────────────────────────────────────────────────────────
   hashInit()
   Zeroes every node in every chain bucket.
   Call once at program startup.
   ────────────────────────────────────────────────────────── */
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

/* ──────────────────────────────────────────────────────────
   computeHash()  (private helper — static)
   Polynomial rolling hash over each character of voterID.
   
   Why multiply by 31?
     31 is a small prime. ASCII values of alphanumeric chars
     are in range [48..122]. Multiplying by 31 ensures each
     character position influences a different set of bits,
     reducing clustering of similar IDs into the same bucket.
   
   Returns: bucket index in [0, HASH_SIZE).
   ────────────────────────────────────────────────────────── */
static unsigned int computeHash(const char *voterID) {
    unsigned int h = 0;
    int i;
    for (i = 0; voterID[i] != '\0'; i++) {
        h = (h * 31 + (unsigned char)voterID[i]) % HASH_SIZE;
    }
    return h;
}

/* ──────────────────────────────────────────────────────────
   hashLookup()
   Checks if voterID is already in the table.
   
   Steps:
     1. Compute bucket index = computeHash(voterID).
     2. Scan all HASH_CHAIN_MAX slots in that bucket.
     3. If any occupied slot matches voterID → return 1 (found).
     4. If scan ends without match → return 0 (not found).
   ────────────────────────────────────────────────────────── */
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

/* ──────────────────────────────────────────────────────────
   hashInsert()
   Inserts voterID into the hash table.
   
   Steps:
     1. Compute bucket index.
     2. Find the first UN-occupied slot in that bucket's chain.
     3. Write the voterID there; mark occupied = 1.
     4. If all HASH_CHAIN_MAX slots are taken → overflow (drop).
        This is acceptable for a PBL with controlled voter counts.
   
   Returns: 1 on success, 0 on overflow (chain full).
   ────────────────────────────────────────────────────────── */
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

/* ──────────────────────────────────────────────────────────
   hashClear()
   Resets the entire hash table (used for simulation restart).
   ────────────────────────────────────────────────────────── */
void hashClear(HashTable *ht) {
    hashInit(ht); /* Re-initialise is equivalent to clearing */
}

/* ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
   STRING / NAME HELPERS
   ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━ */

/* ──────────────────────────────────────────────────────────
   generateRandomName()
   Picks a random first + last name and concatenates them.
   'out' must have at least MAX_NAME_LEN bytes.
   ────────────────────────────────────────────────────────── */
void generateRandomName(char *out) {
    int fi = rand() % FIRST_NAME_COUNT;
    int li = rand() % LAST_NAME_COUNT;
    snprintf(out, MAX_NAME_LEN, "%s %s", FIRST_NAMES[fi], LAST_NAMES[li]);
}

/* ──────────────────────────────────────────────────────────
   generateRandomVoterID()
   Produces IDs in the format "VTxxxxxx" where x is a digit.
   This ensures IDs look like realistic election card numbers.
   'out' must have at least MAX_ID_LEN bytes.
   ────────────────────────────────────────────────────────── */
void generateRandomVoterID(char *out) {
    int num = rand() % 900000 + 100000; /* range 100000 – 999999 */
    snprintf(out, MAX_ID_LEN, "VT%06d", num);
}

/* ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
   TIME HELPERS
   ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━ */

/* ──────────────────────────────────────────────────────────
   getTimestampStr()
   Converts the current local time into "YYYY-MM-DD HH:MM:SS".
   Uses localtime() and strftime() from <time.h>.
   ────────────────────────────────────────────────────────── */
void getTimestampStr(char *buf, int bufSize) {
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    strftime(buf, (size_t)bufSize, "%Y-%m-%d %H:%M:%S", tm_info);
}

/* ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
   INPUT / CONSOLE HELPERS
   ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━ */

/* ──────────────────────────────────────────────────────────
   clearInputBuffer()
   Reads and discards characters until a newline or EOF.
   Use this after scanf() to prevent ghost inputs.
   
   Common bug: scanf("%d", &x) leaves '\n' in stdin.
   The next fgets() then reads an empty line instantly.
   This function prevents that problem.
   ────────────────────────────────────────────────────────── */
void clearInputBuffer(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF) {
        /* discard */ ;
    }
}

/* ──────────────────────────────────────────────────────────
   printSeparator()
   Prints 'width' repetitions of character 'ch' then a newline.
   Example: printSeparator('=', 60) prints 60 '=' signs.
   ────────────────────────────────────────────────────────── */
void printSeparator(char ch, int width) {
    int i;
    for (i = 0; i < width; i++) putchar(ch);
    putchar('\n');
}

/* ──────────────────────────────────────────────────────────
   printBanner()
   Prints a centred title between two separator lines.
   Width is fixed at 60 characters for consistent layout.
   ────────────────────────────────────────────────────────── */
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

/* ──────────────────────────────────────────────────────────
   printLabel()
   Prints a section label with surrounding dashes.
   Example: printLabel("BOOTH STATUS") prints:
     --- BOOTH STATUS ---
   ────────────────────────────────────────────────────────── */
void printLabel(const char *label) {
    printf("\n--- %s ---\n", label);
}
