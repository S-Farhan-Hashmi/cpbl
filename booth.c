/*
 * ============================================================
 *  booth.c  —  Booth Management Implementation
 *  AUTO ELECTION BOOTH QUEUE MANAGER
 * ============================================================
 *
 *  Implements the core intelligence of the system:
 *    • initSystem()        — boot-up all booths + analytics
 *    • findBestBooth()     — greedy load balancing
 *    • assignVoter()       — duplicate check + routing
 *    • processBooth()      — simulate one voter voting
 *    • processAllBooths()  — one "tick" of election day
 *    • drainWaitlist()     — auto-move overflow voters
 *    • displayAllBooths()  — console status table
 *
 *  DSA: Greedy Algorithm for Load Balancing.
 *  Always pick the locally optimal choice (shortest queue).
 *  This doesn't guarantee global optimum but is fast (O(B)).
 * ============================================================
 */

#include <stdio.h>
#include <string.h>
#include <time.h>
#include "booth.h"
#include "utils.h"
#include "filehandler.h"

/* Officer names assigned to booths at startup */
static const char *DEFAULT_OFFICERS[] = {
    "Officer Ramesh",
    "Officer Kavitha",
    "Officer Suresh",
    "Officer Anjali",
    "Officer Vikas"
};

/* ──────────────────────────────────────────────────────────
   initSystem()
   Initialises the entire ElectionSystem:
     • Sets number of booths (capped at MAX_BOOTHS).
     • Initialises each booth queue, stats, and metadata.
     • Opens all booths by default.
     • Initialises the central waitlist queue.
     • Initialises the global hash table.
     • Records session start time in analytics.
   ────────────────────────────────────────────────────────── */
void initSystem(ElectionSystem *sys, int numBooths) {
    int i;

    /* Clamp numBooths to valid range */
    if (numBooths < 1) numBooths = 1;
    if (numBooths > MAX_BOOTHS) numBooths = MAX_BOOTHS;
    sys->numBooths = numBooths;

    /* Initialise each booth */
    for (i = 0; i < numBooths; i++) {
        sys->booths[i].boothID = i + 1;  /* 1-based display ID */
        strncpy(sys->booths[i].officerName,
                DEFAULT_OFFICERS[i],
                OFFICER_NAME_LEN - 1);
        sys->booths[i].officerName[OFFICER_NAME_LEN - 1] = '\0';
        sys->booths[i].isOpen = TRUE;    /* All booths start open */

        /* Initialise this booth's queue (all pointers to 0) */
        initQueue(&sys->booths[i].queue);

        /* Zero out statistics for this booth */
        sys->booths[i].stats.votersProcessed   = 0;
        sys->booths[i].stats.totalWaitTime     = 0.0;
        sys->booths[i].stats.peakQueueSize     = 0;
        sys->booths[i].stats.priorityProcessed = 0;
    }

    /* Initialise central overflow waitlist */
    initQueue(&sys->waitlist);

    /* Zero out system-wide analytics */
    sys->analytics.totalVotersArrived   = 0;
    sys->analytics.totalVotersProcessed = 0;
    sys->analytics.duplicatesDetected   = 0;
    sys->analytics.waitlistCount        = 0;
    sys->analytics.totalWaitTimeAll     = 0.0;
    sys->analytics.peakQueueSize        = 0;
    sys->analytics.peakWaitlistSize     = 0;
    sys->analytics.sessionStart         = time(NULL);

    /* Initialise the global hash table for duplicate detection */
    hashInit(&gHashTable);
}

/* ──────────────────────────────────────────────────────────
   openBooth() / closeBooth()
   Toggle a booth's isOpen flag.
   Closed booths are skipped in findBestBooth().
   ────────────────────────────────────────────────────────── */
void openBooth(ElectionSystem *sys, int boothIndex) {
    if (boothIndex >= 0 && boothIndex < sys->numBooths) {
        sys->booths[boothIndex].isOpen = TRUE;
        printf("  [INFO] Booth %d (%s) is now OPEN.\n",
               sys->booths[boothIndex].boothID,
               sys->booths[boothIndex].officerName);
    }
}

void closeBooth(ElectionSystem *sys, int boothIndex) {
    if (boothIndex >= 0 && boothIndex < sys->numBooths) {
        sys->booths[boothIndex].isOpen = FALSE;
        printf("  [INFO] Booth %d (%s) is now CLOSED.\n",
               sys->booths[boothIndex].boothID,
               sys->booths[boothIndex].officerName);
    }
}

/* ──────────────────────────────────────────────────────────
   findBestBooth()
   LOAD BALANCING — Greedy selection.
   
   Algorithm:
     best      = -1
     minSize   = MAX_QUEUE_SIZE + 1   (sentinel: larger than any queue)
     minWait   = very large number

     for each open booth i:
       sz = queueSize(booth[i].queue)
       if sz < minSize:
         best = i; minSize = sz; minWait = booth[i].totalWaitTime
       else if sz == minSize AND booth[i].totalWaitTime < minWait:
         best = i; minWait = booth[i].totalWaitTime
     
     return best   (-1 means no open booth with a free slot)
   
   Time Complexity: O(B) — single pass over all B booths.
   ────────────────────────────────────────────────────────── */
int findBestBooth(const ElectionSystem *sys) {
    int    best      = -1;
    int    minSize   = MAX_QUEUE_SIZE + 1;
    double minWait   = 1e18;  /* arbitrarily large */
    int    i;
    int    sz;
    double wt;

    for (i = 0; i < sys->numBooths; i++) {
        /* Only consider booths that are open AND not full */
        if (!sys->booths[i].isOpen) continue;
        if (isFull(&sys->booths[i].queue)) continue;

        sz = queueSize(&sys->booths[i].queue);
        wt = sys->booths[i].stats.totalWaitTime;

        if (sz < minSize) {
            best    = i;
            minSize = sz;
            minWait = wt;
        } else if (sz == minSize && wt < minWait) {
            /* Tie-break: prefer booth with less accumulated wait */
            best    = i;
            minWait = wt;
        }
    }

    return best;
}

/* ──────────────────────────────────────────────────────────
   assignVoter()
   Main entry point for adding a voter to the system.
   
   Full flow:
     1. Duplicate check via hash table lookup.
        → Duplicate? Log it, increment counter, return 0.
     2. Find the best booth via findBestBooth().
     3. If a booth is available:
           → enqueue into that booth's queue.
           → hashInsert (mark as voted).
           → Update booth peak queue stat.
           → Update system analytics.
           → Log arrival.
           → Return 1.
     4. If no booth available (all full or all closed):
           → Check if waitlist has space.
           → If yes: enqueue to waitlist, log, return 2.
           → If no: system is completely full, return -1.
   
   Return codes:
     1  = successfully assigned to a booth
     2  = placed on waitlist
     0  = duplicate voter (rejected)
    -1  = system full (booth queues + waitlist all full)
   ────────────────────────────────────────────────────────── */
int assignVoter(ElectionSystem *sys, Voter v) {
    int bestBooth;
    int sz;          /* Temp queue size for peak tracking */

    /* ── STEP 1: Duplicate Detection ── */
    if (hashLookup(&gHashTable, v.voterID)) {
        /* This voter ID has already been registered or voted */
        sys->analytics.duplicatesDetected++;
        gHashTable.duplicateCount++;
        logDuplicate(&v, sys->analytics.duplicatesDetected);
        printf("  [DUPLICATE] Voter %s (%s) has already voted! Entry rejected.\n",
               v.voterID, v.name);
        return 0;
    }

    /* ── STEP 2: Find best booth ── */
    bestBooth = findBestBooth(sys);

    if (bestBooth != -1) {
        /* ── STEP 3: Assign to booth ── */
        v.assignedBooth = bestBooth;
        v.arrivalTime   = time(NULL);

        enqueue(&sys->booths[bestBooth].queue, v);
        hashInsert(&gHashTable, v.voterID);

        /* Update peak queue size for this booth */
        sz = queueSize(&sys->booths[bestBooth].queue);
        if (sz > sys->booths[bestBooth].stats.peakQueueSize) {
            sys->booths[bestBooth].stats.peakQueueSize = sz;
        }

        /* Update system-wide peak */
        if (sz > sys->analytics.peakQueueSize) {
            /* (Approximate: just tracks per-booth peak here) */
            sys->analytics.peakQueueSize = sz;
        }

        sys->analytics.totalVotersArrived++;

        /* Log arrival to file */
        logVoterArrival(&v, sys->booths[bestBooth].boothID);

        printf("  [ASSIGNED] %s (%s) → Booth %d [Queue: %d]\n",
               v.name, v.voterID,
               sys->booths[bestBooth].boothID, sz);
        return 1;
    }

    /* ── STEP 4: No booth available — try waitlist ── */
    if (!isFull(&sys->waitlist)) {
        v.assignedBooth = -1;  /* -1 means on waitlist */
        v.arrivalTime   = time(NULL);

        enqueue(&sys->waitlist, v);
        hashInsert(&gHashTable, v.voterID);

        sys->analytics.totalVotersArrived++;
        sys->analytics.waitlistCount++;

        /* Track peak waitlist size */
        sz = queueSize(&sys->waitlist);
        if (sz > sys->analytics.peakWaitlistSize) {
            sys->analytics.peakWaitlistSize = sz;
        }

        logVoterArrival(&v, -1);  /* -1 signals waitlist in log */

        printf("  [WAITLIST] %s (%s) added to central waitlist [WL size: %d]\n",
               v.name, v.voterID, sz);
        return 2;
    }

    /* System is completely full */
    printf("  [FULL] System is at maximum capacity. Voter %s cannot be added.\n",
           v.name);
    return -1;
}

/* ──────────────────────────────────────────────────────────
   processBooth()
   Simulates ONE voter completing their ballot at a booth.
   
   Steps:
     1. Dequeue front voter from the booth's queue.
     2. Mark voter.processed = 1.
     3. Compute wait time = (now - arrivalTime) in minutes.
        (For simulation, each processBooth() call ≈ 2 minutes.)
     4. Update BoothStats and system Analytics.
     5. Log the processed voter.
     6. Call drainWaitlist() to fill the freed slot.
   
   Returns: 1 if processed, 0 if queue was empty.
   ────────────────────────────────────────────────────────── */
int processBooth(ElectionSystem *sys, int boothIndex) {
    Voter  v;
    double waitMin;
    time_t now;

    if (boothIndex < 0 || boothIndex >= sys->numBooths) return 0;
    if (!sys->booths[boothIndex].isOpen) return 0;
    if (isEmpty(&sys->booths[boothIndex].queue)) return 0;

    /* Dequeue the first voter */
    dequeue(&sys->booths[boothIndex].queue, &v);
    v.processed = 1;

    /*
     * Wait time calculation:
     * In a real simulation, arrivalTime and now() would differ by
     * actual clock seconds. Here, each call to processBooth()
     * represents 2 simulated minutes of voting time.
     * We use difftime() for accuracy but add a minimum of 2 minutes.
     */
    now     = time(NULL);
    waitMin = difftime(now, v.arrivalTime) / 60.0;
    if (waitMin < 0.0) waitMin = 0.0;
    /* Add 2 simulated minutes per processing step */
    waitMin += 2.0 * (sys->booths[boothIndex].stats.votersProcessed + 1);
    v.waitTime = waitMin;

    /* Update per-booth statistics */
    sys->booths[boothIndex].stats.votersProcessed++;
    sys->booths[boothIndex].stats.totalWaitTime += waitMin;
    if (v.priority == VOTER_PRIORITY) {
        sys->booths[boothIndex].stats.priorityProcessed++;
    }

    /* Update system-wide analytics */
    sys->analytics.totalVotersProcessed++;
    sys->analytics.totalWaitTimeAll += waitMin;

    /* Log to file */
    logVoterProcessed(&v, sys->booths[boothIndex].boothID, waitMin);

    printf("  [VOTED] %s (%s) finished at Booth %d | Wait: %.1f min\n",
           v.name, v.voterID,
           sys->booths[boothIndex].boothID, waitMin);

    /* Try to fill the freed slot from the waitlist */
    drainWaitlist(sys);

    return 1;
}

/* ──────────────────────────────────────────────────────────
   processAllBooths()
   Calls processBooth() once for every open booth.
   Represents one "time tick" of the election day.
   Booths with empty queues are silently skipped.
   ────────────────────────────────────────────────────────── */
void processAllBooths(ElectionSystem *sys) {
    int i;
    int anyProcessed = 0;

    printf("\n  [TICK] Processing one voter per booth...\n");
    for (i = 0; i < sys->numBooths; i++) {
        if (sys->booths[i].isOpen && !isEmpty(&sys->booths[i].queue)) {
            processBooth(sys, i);
            anyProcessed = 1;
        }
    }
    if (!anyProcessed) {
        printf("  [INFO] All booth queues are currently empty.\n");
    }
}

/* ──────────────────────────────────────────────────────────
   drainWaitlist()
   Moves voters from the central waitlist into booth queues
   whenever a slot becomes available.
   
   Loop:
     while waitlist is not empty:
       find best booth
       if no booth available → break
       dequeue from waitlist
       update voter's assignedBooth
       enqueue to that booth
       log the transfer
   
   This loop continues until either the waitlist is empty
   or all booths are full again.
   ────────────────────────────────────────────────────────── */
void drainWaitlist(ElectionSystem *sys) {
    int   bestBooth;
    Voter wv;

    while (!isEmpty(&sys->waitlist)) {
        bestBooth = findBestBooth(sys);
        if (bestBooth == -1) break;  /* All booths full again */

        dequeue(&sys->waitlist, &wv);
        wv.assignedBooth = bestBooth;

        enqueue(&sys->booths[bestBooth].queue, wv);

        printf("  [WAITLIST→BOOTH] %s moved from waitlist to Booth %d\n",
               wv.name, sys->booths[bestBooth].boothID);

        logVoterArrival(&wv, sys->booths[bestBooth].boothID);
    }
}

/* ──────────────────────────────────────────────────────────
   displayAllBooths()
   Prints a status table for every booth.
   Columns: Booth ID | Officer | Status | Queue | Peak
   ────────────────────────────────────────────────────────── */
void displayAllBooths(const ElectionSystem *sys) {
    int i;

    printf("\n  %-8s  %-22s  %-8s  %-7s  %-5s  %-10s\n",
           "Booth", "Officer", "Status", "Queue", "Peak", "Processed");
    printf("  %-8s  %-22s  %-8s  %-7s  %-5s  %-10s\n",
           "-----", "-------", "------", "-----", "----", "---------");

    for (i = 0; i < sys->numBooths; i++) {
        printf("  %-8d  %-22s  %-8s  %-7d  %-5d  %-10d\n",
               sys->booths[i].boothID,
               sys->booths[i].officerName,
               sys->booths[i].isOpen ? "OPEN" : "CLOSED",
               queueSize(&sys->booths[i].queue),
               sys->booths[i].stats.peakQueueSize,
               sys->booths[i].stats.votersProcessed);
    }

    /* Waitlist info */
    printf("\n  Central Waitlist: %d voter(s) waiting\n",
           queueSize(&sys->waitlist));
}
