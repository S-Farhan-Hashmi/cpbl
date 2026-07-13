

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

    /* Initialise the global priority heap */
    heapInit(&sys->priorityHeap);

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


void openBooth(ElectionSystem *sys, int boothIndex) {
    if (boothIndex >= 0 && boothIndex < sys->numBooths) {
        sys->booths[boothIndex].isOpen = TRUE;
        printf("  [INFO] Booth %d (%s) is now OPEN.\n",
               sys->booths[boothIndex].boothID,
               sys->booths[boothIndex].officerName);
        logReplayEvent("BOOTH_OPEN", sys->booths[boothIndex].officerName);
    }
}

void closeBooth(ElectionSystem *sys, int boothIndex) {
    if (boothIndex >= 0 && boothIndex < sys->numBooths) {
        sys->booths[boothIndex].isOpen = FALSE;
        printf("  [INFO] Booth %d (%s) is now CLOSED.\n",
               sys->booths[boothIndex].boothID,
               sys->booths[boothIndex].officerName);
        logReplayEvent("BOOTH_CLOSE", sys->booths[boothIndex].officerName);
    }
}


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


int assignVoter(ElectionSystem *sys, Voter v) {
    int bestBooth;
    int sz;          /* Temp queue size for peak tracking */
    char detail[128];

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

    /* ── STEP 2: Route priority voters into the min-heap ── */
    if (v.priority == VOTER_PRIORITY) {
        v.arrivalTime = time(NULL);
        v.assignedBooth = -1;  /* Will be assigned when dispatched from heap */

        if (heapInsert(&sys->priorityHeap, v)) {
            hashInsert(&gHashTable, v.voterID);
            sys->analytics.totalVotersArrived++;

            snprintf(detail, sizeof(detail), "%s | %s | PRIORITY-HEAP",
                     v.voterID, v.name);
            logReplayEvent("ARRIVE_PRIORITY", detail);
            logVoterArrival(&v, -2);  /* -2 signals priority heap in log */

            printf("  [PRIORITY-HEAP] %s (%s) -> Priority Heap [Heap size: %d]\n",
                   v.name, v.voterID, heapSize(&sys->priorityHeap));
            return 1;
        } else {
            /* Heap full — fall through to normal assignment */
            printf("  [WARN] Priority heap full. Treating %s as normal voter.\n",
                   v.name);
        }
    }

    /* ── STEP 3: Find best booth for normal voters ── */
    bestBooth = findBestBooth(sys);

    if (bestBooth != -1) {
        /* ── STEP 4: Assign to booth queue ── */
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
            sys->analytics.peakQueueSize = sz;
        }

        sys->analytics.totalVotersArrived++;

        /* Log arrival to file and replay log */
        logVoterArrival(&v, sys->booths[bestBooth].boothID);
        snprintf(detail, sizeof(detail), "%s | %s | Booth %d",
                 v.voterID, v.name, sys->booths[bestBooth].boothID);
        logReplayEvent("ARRIVE", detail);

        printf("  [ASSIGNED] %s (%s) -> Booth %d [Queue: %d]\n",
               v.name, v.voterID,
               sys->booths[bestBooth].boothID, sz);
        return 1;
    }

    /* ── STEP 5: No booth available — try waitlist ── */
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
        snprintf(detail, sizeof(detail), "%s | %s | WAITLIST",
                 v.voterID, v.name);
        logReplayEvent("ARRIVE_WAITLIST", detail);

        printf("  [WAITLIST] %s (%s) added to central waitlist [WL size: %d]\n",
               v.name, v.voterID, sz);
        return 2;
    }

    /* System is completely full */
    printf("  [FULL] System is at maximum capacity. Voter %s cannot be added.\n",
           v.name);
    return -1;
}


int processBooth(ElectionSystem *sys, int boothIndex) {
    Voter  v;
    double waitMin;
    time_t now;
    int    fromHeap = 0;
    char   detail[128];

    if (boothIndex < 0 || boothIndex >= sys->numBooths) return 0;
    if (!sys->booths[boothIndex].isOpen) return 0;

    /*
     * ── Priority dispatch: if the global heap is non-empty,
     *    pull the earliest-arrived priority voter and process them
     *    at this booth before touching the regular queue. ──
     */
    if (!heapIsEmpty(&sys->priorityHeap)) {
        heapExtractMin(&sys->priorityHeap, &v);
        v.assignedBooth = boothIndex;
        fromHeap = 1;
    } else if (!isEmpty(&sys->booths[boothIndex].queue)) {
        /* Normal FIFO dequeue */
        dequeue(&sys->booths[boothIndex].queue, &v);
    } else {
        return 0;  /* Nothing to process */
    }

    v.processed = 1;

    /*
     * Wait time calculation:
     * Each call to processBooth() represents 2 simulated minutes of voting.
     */
    now     = time(NULL);
    waitMin = difftime(now, v.arrivalTime) / 60.0;
    if (waitMin < 0.0) waitMin = 0.0;
    waitMin += 2.0 * (sys->booths[boothIndex].stats.votersProcessed + 1);
    v.waitTime = waitMin;

    /* Update per-booth statistics */
    sys->booths[boothIndex].stats.votersProcessed++;
    sys->booths[boothIndex].stats.totalWaitTime += waitMin;
    if (v.priority == VOTER_PRIORITY || fromHeap) {
        sys->booths[boothIndex].stats.priorityProcessed++;
    }

    /* Update system-wide analytics */
    sys->analytics.totalVotersProcessed++;
    sys->analytics.totalWaitTimeAll += waitMin;

    /* Log to files */
    logVoterProcessed(&v, sys->booths[boothIndex].boothID, waitMin);
    snprintf(detail, sizeof(detail), "%s | %s | Booth %d | %.1f min%s",
             v.voterID, v.name,
             sys->booths[boothIndex].boothID, waitMin,
             fromHeap ? " | PRIORITY" : "");
    logReplayEvent("VOTED", detail);

    printf("  [VOTED] %s (%s) finished at Booth %d | Wait: %.1f min%s\n",
           v.name, v.voterID,
           sys->booths[boothIndex].boothID, waitMin,
           fromHeap ? " [PRIORITY]" : "");

    /* Try to fill the freed slot from the waitlist */
    drainWaitlist(sys);

    return 1;
}


void processAllBooths(ElectionSystem *sys) {
    int i;
    int anyProcessed = 0;
    char detail[32];

    printf("\n  [TICK] Processing one voter per booth...\n");

    /* Log the tick event for replay */
    snprintf(detail, sizeof(detail), "Heap=%d WL=%d",
             heapSize(&sys->priorityHeap),
             queueSize(&sys->waitlist));
    logReplayEvent("TICK", detail);

    for (i = 0; i < sys->numBooths; i++) {
        /* Process if: open AND (has queue voters OR priority heap is non-empty) */
        if (sys->booths[i].isOpen &&
            (!isEmpty(&sys->booths[i].queue) || !heapIsEmpty(&sys->priorityHeap))) {
            processBooth(sys, i);
            anyProcessed = 1;
        }
    }
    if (!anyProcessed) {
        printf("  [INFO] All booth queues are currently empty.\n");
    }
}


void drainWaitlist(ElectionSystem *sys) {
    int   bestBooth;
    Voter wv;

    while (!isEmpty(&sys->waitlist)) {
        bestBooth = findBestBooth(sys);
        if (bestBooth == -1) break;  /* All booths full again */

        dequeue(&sys->waitlist, &wv);
        wv.assignedBooth = bestBooth;

        enqueue(&sys->booths[bestBooth].queue, wv);

        printf("  [WAITLIST->BOOTH] %s moved from waitlist to Booth %d\n",
               wv.name, sys->booths[bestBooth].boothID);

        logVoterArrival(&wv, sys->booths[bestBooth].boothID);
    }
}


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
    printf("\n  Central Waitlist  : %d voter(s) waiting\n",
           queueSize(&sys->waitlist));
    printf("  Priority Heap     : %d voter(s) queued\n",
           heapSize(&sys->priorityHeap));
}
