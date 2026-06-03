/*
 * ============================================================
 *  analytics.c  —  Analytics Dashboard Implementation
 *  AUTO ELECTION BOOTH QUEUE MANAGER
 * ============================================================
 *
 *  Reads accumulated statistics from the ElectionSystem struct
 *  and displays them in a formatted console dashboard.
 *
 *  No calculation is done during voting — all stats are updated
 *  incrementally in booth.c as voters arrive and are processed.
 *  This module only READS and DISPLAYS.
 *
 *  Efficiency Formula:
 *    efficiency = (processed / (processed + queueNow)) * 100
 *    → 100% means all voters who arrived have been processed.
 *    → 0%  means no voters have been processed yet.
 * ============================================================
 */

#include <stdio.h>
#include <time.h>
#include "analytics.h"
#include "booth.h"
#include "queue.h"
#include "utils.h"

/* ──────────────────────────────────────────────────────────
   calculateEfficiency()
   Returns a 0.0–100.0 efficiency score for one booth.
   
   A booth with 50 processed and 10 still waiting scores:
     (50 / (50 + 10)) * 100 = 83.3%
   
   A booth with 0 processed always scores 0.0 (avoid /0).
   ────────────────────────────────────────────────────────── */
double calculateEfficiency(const Booth *booth) {
    int processed = booth->stats.votersProcessed;
    int inQueue   = queueSize(&booth->queue);
    int total     = processed + inQueue;

    if (total == 0) return 0.0;
    return ((double)processed / (double)total) * 100.0;
}

/* ──────────────────────────────────────────────────────────
   showSystemSummary()
   Prints the high-level system-wide statistics panel.
   ────────────────────────────────────────────────────────── */
void showSystemSummary(const ElectionSystem *sys) {
    double avgWait = 0.0;
    double sessionMinutes;
    time_t now = time(NULL);
    char   startBuf[24];
    int    processed = sys->analytics.totalVotersProcessed;

    /* Compute average wait time across all processed voters */
    if (processed > 0) {
        avgWait = sys->analytics.totalWaitTimeAll / (double)processed;
    }

    /* Format session start time */
    {
        struct tm *tm_info = localtime(&sys->analytics.sessionStart);
        strftime(startBuf, sizeof(startBuf), "%Y-%m-%d %H:%M:%S", tm_info);
    }

    sessionMinutes = difftime(now, sys->analytics.sessionStart) / 60.0;

    printLabel("SYSTEM SUMMARY");
    printf("  %-28s : %s\n",   "Session Start",        startBuf);
    printf("  %-28s : %.1f min\n", "Session Duration",  sessionMinutes);
    printf("  %-28s : %d\n",   "Total Voters Arrived",  sys->analytics.totalVotersArrived);
    printf("  %-28s : %d\n",   "Total Voters Processed", sys->analytics.totalVotersProcessed);
    printf("  %-28s : %d\n",   "Currently in Queues",
           sys->analytics.totalVotersArrived - sys->analytics.totalVotersProcessed
           - queueSize(&sys->waitlist));
    printf("  %-28s : %d\n",   "Currently in Waitlist",  queueSize(&sys->waitlist));
    printf("  %-28s : %d\n",   "Duplicates Detected",    sys->analytics.duplicatesDetected);
    printf("  %-28s : %d\n",   "Waitlist Entries Total",  sys->analytics.waitlistCount);
    printf("  %-28s : %.2f min\n", "Average Wait Time",  avgWait);
    printf("  %-28s : %d\n",   "Peak Queue Size (Booth)", sys->analytics.peakQueueSize);
    printf("  %-28s : %d\n",   "Peak Waitlist Size",      sys->analytics.peakWaitlistSize);
    printf("  %-28s : %d\n",   "Active Booths",           sys->numBooths);
}

/* ──────────────────────────────────────────────────────────
   showBoothStats()
   Prints a formatted table of per-booth performance metrics.
   
   Columns:
     Booth | Officer | Open? | Processed | PriorityP | AvgWait | PeakQ | Effic%
   ────────────────────────────────────────────────────────── */
void showBoothStats(const ElectionSystem *sys) {
    int    i;
    double avgWait;
    double effic;

    printLabel("BOOTH-WISE STATISTICS");
    printf("  %-6s  %-20s  %-6s  %-10s  %-10s  %-8s  %-5s  %-7s\n",
           "Booth", "Officer", "Status", "Processed", "Priority", "AvgWait", "PeakQ", "Effic%");
    printf("  %-6s  %-20s  %-6s  %-10s  %-10s  %-8s  %-5s  %-7s\n",
           "-----", "-------", "------", "---------", "--------", "-------", "-----", "------");

    for (i = 0; i < sys->numBooths; i++) {
        /* Average wait time for this booth */
        if (sys->booths[i].stats.votersProcessed > 0) {
            avgWait = sys->booths[i].stats.totalWaitTime
                    / sys->booths[i].stats.votersProcessed;
        } else {
            avgWait = 0.0;
        }

        /* Efficiency score */
        effic = calculateEfficiency(&sys->booths[i]);

        printf("  %-6d  %-20s  %-6s  %-10d  %-10d  %-8.1f  %-5d  %-6.1f%%\n",
               sys->booths[i].boothID,
               sys->booths[i].officerName,
               sys->booths[i].isOpen ? "OPEN" : "CLOSED",
               sys->booths[i].stats.votersProcessed,
               sys->booths[i].stats.priorityProcessed,
               avgWait,
               sys->booths[i].stats.peakQueueSize,
               effic);
    }
}

/* ──────────────────────────────────────────────────────────
   showAllQueues()
   Calls displayQueue() for every booth, then shows waitlist.
   ────────────────────────────────────────────────────────── */
void showAllQueues(const ElectionSystem *sys) {
    int i;

    printLabel("CURRENT QUEUE CONTENTS");
    for (i = 0; i < sys->numBooths; i++) {
        displayQueue(&sys->booths[i].queue, sys->booths[i].boothID);
    }

    /* Display waitlist as "Booth 0" for display purposes */
    printf("  CENTRAL WAITLIST [%d voter(s)]:\n", queueSize(&sys->waitlist));
    if (isEmpty(&sys->waitlist)) {
        printf("  (Waitlist is empty)\n");
    } else {
        int j;
        for (j = sys->waitlist.front; j < sys->waitlist.rear; j++) {
            printf("    [%d] %s  (%s)  %s\n",
                   j - sys->waitlist.front + 1,
                   sys->waitlist.data[j].voterID,
                   sys->waitlist.data[j].name,
                   (sys->waitlist.data[j].priority == VOTER_PRIORITY)
                   ? "[PRIORITY]" : "");
        }
    }
    printf("\n");
}

/* ──────────────────────────────────────────────────────────
   showDashboard()
   Master function — prints the full analytics dashboard.
   Calls: showSystemSummary(), showBoothStats(), showAllQueues().
   ────────────────────────────────────────────────────────── */
void showDashboard(const ElectionSystem *sys) {
    printBanner("ANALYTICS DASHBOARD");
    showSystemSummary(sys);
    printf("\n");
    showBoothStats(sys);
    printf("\n");
    showAllQueues(sys);
    printSeparator('=', 60);
}
