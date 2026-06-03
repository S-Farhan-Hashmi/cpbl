/*
 * ============================================================
 *  booth.h  —  Booth Management Module (Header)
 *  AUTO ELECTION BOOTH QUEUE MANAGER
 * ============================================================
 *
 *  Each physical voting booth is represented by ONE Booth struct.
 *  The Booth owns:
 *    - Its own Queue of waiting voters.
 *    - Per-booth statistics (processed count, wait time, peak).
 *    - Metadata (officer name, open/closed status).
 *
 *  The ElectionSystem struct at the bottom of this header
 *  binds everything together as the single "god object" passed
 *  around the program.
 * ============================================================
 */

#ifndef BOOTH_H
#define BOOTH_H

#include "voter.h"
#include "queue.h"

/* ─────────────────────────────────────────────
   PER-BOOTH STATISTICS STRUCT
   Tracks performance metrics for each booth.
   ───────────────────────────────────────────── */
typedef struct {
    int    votersProcessed;    /* Total voters who voted at this booth         */
    double totalWaitTime;      /* Sum of all wait times (for average calc)     */
    int    peakQueueSize;      /* Highest number of voters in queue at once    */
    int    priorityProcessed;  /* Count of priority voters processed here      */
} BoothStats;

/* ─────────────────────────────────────────────
   BOOTH STRUCT
   Represents one physical voting booth.
   ───────────────────────────────────────────── */
typedef struct {
    int        boothID;                    /* Unique identifier (1-based display) */
    char       officerName[OFFICER_NAME_LEN]; /* Name of presiding officer       */
    int        isOpen;                     /* 1 = accepting voters; 0 = closed    */
    Queue      queue;                      /* This booth's voter queue            */
    BoothStats stats;                      /* Performance metrics                 */
} Booth;

/* ─────────────────────────────────────────────
   ELECTION SYSTEM STRUCT  (The "God Object")
   Passed by pointer everywhere in the program.
   Contains ALL global state.
   ───────────────────────────────────────────── */
typedef struct {
    Booth     booths[MAX_BOOTHS];       /* Array of all booths in the system     */
    int       numBooths;                /* How many booths are configured         */
    Queue     waitlist;                 /* Central overflow queue                 */
    Analytics analytics;               /* System-wide statistics                  */
} ElectionSystem;

/* ─────────────────────────────────────────────
   FUNCTION DECLARATIONS
   (Implementations in booth.c)
   ───────────────────────────────────────────── */

/* Initialise the full ElectionSystem (booths, queues, analytics) */
void initSystem(ElectionSystem *sys, int numBooths);

/* Set a booth's status to OPEN */
void openBooth(ElectionSystem *sys, int boothIndex);

/* Set a booth's status to CLOSED */
void closeBooth(ElectionSystem *sys, int boothIndex);

/*
 * findBestBooth()
 * LOAD BALANCING — Greedy Algorithm.
 *
 * Scans all OPEN booths and returns the index of the one
 * with the SHORTEST queue.
 * Tie-break: choose the booth with lower estimated wait time.
 *
 * Returns: booth index (0-based) on success, -1 if all booths
 *          are closed or all queues are full.
 *
 * Time Complexity: O(B) where B = number of booths.
 */
int findBestBooth(const ElectionSystem *sys);

/*
 * assignVoter()
 * Main entry point for adding a new voter to the system.
 *
 * Flow:
 *   1. Run duplicate check (hash table).
 *   2. Find best booth via findBestBooth().
 *   3. If booth found  → enqueue to that booth's queue.
 *   4. If no booth     → enqueue to central waitlist.
 *   5. Update analytics.
 *   6. Log activity.
 *
 * Returns: 1 = assigned to booth, 2 = placed in waitlist,
 *          0 = duplicate detected, -1 = system full.
 */
int assignVoter(ElectionSystem *sys, Voter v);

/*
 * processBooth()
 * Dequeues ONE voter from a specified booth's queue (simulating
 * the voter casting their ballot and leaving).
 *
 * After processing:
 *   - Updates BoothStats (processed count, wait time).
 *   - Calls drainWaitlist() to fill the freed slot.
 *   - Logs the completion.
 *
 * Returns: 1 if a voter was processed, 0 if queue was empty.
 */
int processBooth(ElectionSystem *sys, int boothIndex);

/*
 * processAllBooths()
 * Calls processBooth() once for every open booth in sequence.
 * Simulates one "time tick" of the election day.
 */
void processAllBooths(ElectionSystem *sys);

/*
 * drainWaitlist()
 * Checks if the waitlist has voters AND if any open booth
 * has a free slot. If so, moves one voter from the waitlist
 * into the best available booth queue.
 *
 * Called automatically after every processBooth().
 * Time Complexity: O(B) for finding best booth + O(n) enqueue.
 */
void drainWaitlist(ElectionSystem *sys);

/* Display a status summary of all booths (IDs, officer, queue size) */
void displayAllBooths(const ElectionSystem *sys);

#endif /* BOOTH_H */
