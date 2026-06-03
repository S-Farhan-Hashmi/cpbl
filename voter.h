/*
 * ============================================================
 *  voter.h  —  Core Data Types & System-Wide Constants
 *  AUTO ELECTION BOOTH QUEUE MANAGER
 * ============================================================
 *
 *  This header is the "single source of truth" for every
 *  struct and constant used across the project.
 *  Include this first in every .c file.
 *
 *  DSA Concept: Struct composition — small structs are
 *  nested inside larger ones (Voter → Queue → Booth → System).
 * ============================================================
 */

#ifndef VOTER_H
#define VOTER_H

#include <time.h>   /* time_t */

/* ─────────────────────────────────────────────
   SYSTEM-WIDE CONSTANTS
   Change these to scale the simulation up/down.
   ───────────────────────────────────────────── */
#define MAX_BOOTHS        5      /* Number of physical voting booths          */
#define MAX_QUEUE_SIZE   20      /* Maximum voters per booth queue             */
#define MAX_WAITLIST    100      /* Central overflow waitlist capacity          */
#define MAX_VOTERS      500      /* Maximum unique voters in one session        */
#define MAX_NAME_LEN     50      /* Maximum characters in a voter's name        */
#define MAX_ID_LEN       12      /* Maximum characters in a voter ID string     */
#define HASH_SIZE      1009      /* Hash table bucket count (prime for spread)  */
#define HASH_CHAIN_MAX   10      /* Max chain length per bucket (static pool)   */
#define OFFICER_NAME_LEN 40      /* Maximum length of booth officer name        */

/* ─────────────────────────────────────────────
   BOOLEAN CONVENIENCE MACROS
   (C89/C90 compatible — no stdbool.h needed)
   ───────────────────────────────────────────── */
#define TRUE  1
#define FALSE 0

/* ─────────────────────────────────────────────
   VOTER TYPE ENUM
   Used to control priority insertion logic.
   ───────────────────────────────────────────── */
typedef enum {
    VOTER_NORMAL   = 0,   /* Regular voter — goes to rear of queue   */
    VOTER_PRIORITY = 1    /* Senior / disabled / pregnant — priority  */
} VoterType;

/* ─────────────────────────────────────────────
   VOTER STRUCT
   Central record for every person in the system.
   ───────────────────────────────────────────── */
typedef struct {
    char     voterID[MAX_ID_LEN];  /* Unique 8-digit alphanumeric ID          */
    char     name[MAX_NAME_LEN];   /* Full name of the voter                  */
    VoterType priority;            /* VOTER_PRIORITY or VOTER_NORMAL           */
    time_t   arrivalTime;          /* Unix timestamp when voter arrived        */
    int      assignedBooth;        /* Booth index (0-based); -1 = waitlist     */
    double   waitTime;             /* Minutes waited before voting (computed)  */
    int      processed;            /* 1 = voted and left; 0 = still in system  */
} Voter;

/* ─────────────────────────────────────────────
   ANALYTICS ACCUMULATOR STRUCT
   Aggregates system-wide statistics.
   Updated every time a voter is processed.
   ───────────────────────────────────────────── */
typedef struct {
    int    totalVotersArrived;   /* Count of all unique arrivals              */
    int    totalVotersProcessed; /* Count who have voted and left             */
    int    duplicatesDetected;   /* Count of rejected duplicate attempts      */
    int    waitlistCount;        /* How many voters went through waitlist      */
    double totalWaitTimeAll;     /* Sum of wait times for avg calculation      */
    int    peakQueueSize;        /* Highest total queue length ever recorded   */
    int    peakWaitlistSize;     /* Highest waitlist length ever recorded      */
    time_t sessionStart;         /* When the system was initialised            */
} Analytics;

#endif /* VOTER_H */
