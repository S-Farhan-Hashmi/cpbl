/*
 * ============================================================
 *  utils.h  —  Utilities, Hash Table & Helper Functions
 *  AUTO ELECTION BOOTH QUEUE MANAGER
 * ============================================================
 *
 *  This module provides:
 *    1. HASH TABLE for duplicate voter detection.
 *    2. String helpers (random name generation).
 *    3. Time helpers (timestamp formatting).
 *    4. Input helpers (clear stdin buffer).
 *    5. Console helpers (coloured headers, separators).
 *
 *  DSA CONCEPT: HASH TABLE with Separate Chaining.
 *
 *  Why a hash table for duplicate detection?
 *    - O(1) average-case lookup — much faster than a linear
 *      scan through an array of 500 voters.
 *    - Real-world election systems use similar ID-based sets.
 *
 *  Implementation: Static pool (no malloc/free) for safety.
 *    - Each bucket holds up to HASH_CHAIN_MAX IDs.
 *    - Overflow bucket entries are silently dropped (acceptable
 *      for a PBL; in production use dynamic chaining).
 *
 *  Hash Function: Polynomial rolling hash
 *    h = 0
 *    for each char c at index i:
 *        h = (h * 31 + c) % HASH_SIZE
 *    This distributes voter IDs evenly across buckets.
 * ============================================================
 */

#ifndef UTILS_H
#define UTILS_H

#include "voter.h"

/* ─────────────────────────────────────────────
   HASH TABLE NODE (static chain entry)
   ───────────────────────────────────────────── */
typedef struct {
    char  voterID[MAX_ID_LEN];   /* The stored voter ID                   */
    int   occupied;              /* 1 = slot in use; 0 = free             */
} HashNode;

/* ─────────────────────────────────────────────
   HASH TABLE STRUCT
   One-dimensional array of buckets.
   Each bucket is a small fixed-length chain.
   ───────────────────────────────────────────── */
typedef struct {
    HashNode chains[HASH_SIZE][HASH_CHAIN_MAX]; /* Static 2-D chain pool */
    int      duplicateCount;                    /* Running duplicate tally */
} HashTable;

/* Global hash table — declared here, defined in utils.c */
extern HashTable gHashTable;

/* ─────────────────────────────────────────────
   HASH TABLE FUNCTIONS
   ───────────────────────────────────────────── */

/* Initialise all buckets to empty */
void hashInit(HashTable *ht);

/*
 * hashInsert()
 * Inserts a voter ID into the hash table.
 * Returns: 1 on success, 0 if bucket chain is full (rare).
 */
int hashInsert(HashTable *ht, const char *voterID);

/*
 * hashLookup()
 * Checks whether a voter ID already exists in the table.
 * Returns: 1 if found (duplicate), 0 if not found (new voter).
 * Time Complexity: O(1) avg, O(HASH_CHAIN_MAX) worst.
 */
int hashLookup(const HashTable *ht, const char *voterID);

/* Clear the entire hash table (for resetting the simulation) */
void hashClear(HashTable *ht);

/* ─────────────────────────────────────────────
   STRING / NAME HELPERS
   ───────────────────────────────────────────── */

/*
 * generateRandomName()
 * Fills 'out' (size MAX_NAME_LEN) with a random first + last name
 * from built-in name arrays. No external files needed.
 */
void generateRandomName(char *out);

/*
 * generateRandomVoterID()
 * Fills 'out' (size MAX_ID_LEN) with a random 8-char alphanumeric ID.
 * Format: "VT" + 6 digits, e.g. "VT304821".
 */
void generateRandomVoterID(char *out);

/* ─────────────────────────────────────────────
   TIME HELPERS
   ───────────────────────────────────────────── */

/*
 * getTimestampStr()
 * Fills 'buf' (size >= 20) with current local time as
 * "YYYY-MM-DD HH:MM:SS".
 */
void getTimestampStr(char *buf, int bufSize);

/* ─────────────────────────────────────────────
   INPUT / CONSOLE HELPERS
   ───────────────────────────────────────────── */

/* Discards all characters remaining in stdin up to (and including) newline */
void clearInputBuffer(void);

/* Prints a decorative separator line of a given character, given width */
void printSeparator(char ch, int width);

/* Prints a centred title banner */
void printBanner(const char *title);

/* Prints a coloured/bold-like label using ANSI escape codes (optional) */
void printLabel(const char *label);

#endif /* UTILS_H */
