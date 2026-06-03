/*
 * ============================================================
 *  filehandler.c  —  File I/O & Logging Implementation
 *  AUTO ELECTION BOOTH QUEUE MANAGER
 * ============================================================
 *
 *  Manages three log files:
 *    logs/system_log.txt   — every arrival and voting event
 *    logs/duplicate_log.txt— every duplicate voter rejection
 *    logs/report.txt       — full end-of-session report
 *
 *  All files opened in APPEND mode ("a") so history accumulates
 *  across multiple runs. Each run is delineated by a session
 *  header written in initLogs() and a footer in closeLogs().
 *
 *  File format design:
 *    Pipe-separated (|) for easy parsing if needed later.
 *    Human-readable timestamps for manual review.
 *
 *  Error handling:
 *    If fopen() fails (e.g., no write permission), the program
 *    prints a warning but continues running — file logging is
 *    non-critical; the console simulation still works.
 * ============================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "filehandler.h"
#include "utils.h"

/* ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
   PRIVATE HELPER: writeToFile()
   Opens a file in append mode, writes one formatted line,
   then closes it. This "open-write-close" pattern avoids
   leaving file handles open indefinitely.
   ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━ */
static void writeToFile(const char *path, const char *line) {
    FILE *fp = fopen(path, "a");
    if (fp == NULL) {
        /* Non-fatal: warn but don't crash */
        printf("  [WARNING] Could not open log file: %s\n", path);
        return;
    }
    fprintf(fp, "%s\n", line);
    fclose(fp);
}

/* ──────────────────────────────────────────────────────────
   initLogs()
   Creates the logs directory (via a dummy file creation trick
   — C standard library has no mkdir(), but the directory
   must already exist or be created by the user/Makefile).
   
   Writes a session-start header to system_log.txt and
   duplicate_log.txt so each run is clearly delineated.
   ────────────────────────────────────────────────────────── */
void initLogs(void) {
    char  ts[24];
    char  line[256];
    FILE *fp;

    getTimestampStr(ts, sizeof(ts));

    /* ── Create logs directory marker ── */
    /* On Windows/Linux, attempt to open a file in the logs/ dir.
       If the directory doesn't exist this will fail, then we warn. */
    fp = fopen(SYSTEM_LOG_PATH, "a");
    if (fp == NULL) {
        printf("  [WARNING] Cannot write to 'logs/' directory.\n");
        printf("  Please create a 'logs' folder in the project directory.\n");
        printf("  File logging will be disabled for this session.\n\n");
        return;
    }
    fclose(fp);

    /* ── system_log.txt session header ── */
    snprintf(line, sizeof(line),
             "\n========================================\n"
             "SESSION START : %s\n"
             "========================================", ts);
    writeToFile(SYSTEM_LOG_PATH, line);

    /* ── duplicate_log.txt session header ── */
    snprintf(line, sizeof(line),
             "\n========================================\n"
             "SESSION START : %s\n"
             "========================================", ts);
    writeToFile(DUPE_LOG_PATH, line);

    printf("  [LOGS] Logging initialised. Files: %s, %s, %s\n\n",
           SYSTEM_LOG_PATH, DUPE_LOG_PATH, REPORT_PATH);
}

/* ──────────────────────────────────────────────────────────
   logVoterArrival()
   Called by assignVoter() every time a voter is accepted
   into either a booth queue or the waitlist.
   
   Line format:
     [TIMESTAMP] ARRIVE | VoterID | Name | Priority | Destination
   ────────────────────────────────────────────────────────── */
void logVoterArrival(const Voter *v, int boothID) {
    char ts[24];
    char line[256];
    char destination[32];

    getTimestampStr(ts, sizeof(ts));

    if (boothID == -1) {
        snprintf(destination, sizeof(destination), "WAITLIST");
    } else {
        snprintf(destination, sizeof(destination), "Booth %d", boothID);
    }

    snprintf(line, sizeof(line),
             "[%s] ARRIVE  | %-12s | %-24s | %-8s | %s",
             ts,
             v->voterID,
             v->name,
             (v->priority == VOTER_PRIORITY) ? "PRIORITY" : "Normal",
             destination);

    writeToFile(SYSTEM_LOG_PATH, line);
}

/* ──────────────────────────────────────────────────────────
   logVoterProcessed()
   Called by processBooth() when a voter finishes voting.
   
   Line format:
     [TIMESTAMP] VOTED  | VoterID | Name | Booth | WaitMin
   ────────────────────────────────────────────────────────── */
void logVoterProcessed(const Voter *v, int boothID, double waitMin) {
    char ts[24];
    char line[256];

    getTimestampStr(ts, sizeof(ts));

    snprintf(line, sizeof(line),
             "[%s] VOTED   | %-12s | %-24s | Booth %-2d | %.1f min",
             ts,
             v->voterID,
             v->name,
             boothID,
             waitMin);

    writeToFile(SYSTEM_LOG_PATH, line);
}

/* ──────────────────────────────────────────────────────────
   logDuplicate()
   Called by assignVoter() when a duplicate voter ID is found.
   
   Line format:
     [TIMESTAMP] DUPLICATE | VoterID | Name | Attempt#
   ────────────────────────────────────────────────────────── */
void logDuplicate(const Voter *v, int attemptNumber) {
    char ts[24];
    char line[256];

    getTimestampStr(ts, sizeof(ts));

    snprintf(line, sizeof(line),
             "[%s] DUPLICATE | %-12s | %-24s | Attempt #%d",
             ts,
             v->voterID,
             v->name,
             attemptNumber);

    writeToFile(DUPE_LOG_PATH, line);
}

/* ──────────────────────────────────────────────────────────
   generateReport()
   Writes a comprehensive end-of-session analytics report
   to logs/report.txt.
   
   Sections:
     1. Report header (timestamp, session duration)
     2. System-wide statistics
     3. Per-booth statistics table
     4. Hash table usage note
     5. Recommendations (based on efficiency scores)
   ────────────────────────────────────────────────────────── */
void generateReport(const ElectionSystem *sys) {
    FILE   *fp;
    char    ts[24];
    int     i;
    double  avgWait  = 0.0;
    double  effic;
    double  sessionMin;
    time_t  now      = time(NULL);
    int     processed = sys->analytics.totalVotersProcessed;

    fp = fopen(REPORT_PATH, "a");
    if (fp == NULL) {
        printf("  [ERROR] Could not create report file: %s\n", REPORT_PATH);
        return;
    }

    getTimestampStr(ts, sizeof(ts));
    sessionMin = difftime(now, sys->analytics.sessionStart) / 60.0;

    if (processed > 0) {
        avgWait = sys->analytics.totalWaitTimeAll / (double)processed;
    }

    /* ── Report Header ── */
    fprintf(fp,
            "\n"
            "============================================================\n"
            "       AUTO ELECTION BOOTH QUEUE MANAGER — SESSION REPORT\n"
            "============================================================\n"
            "Report Generated : %s\n"
            "Session Duration : %.1f minutes\n"
            "============================================================\n\n",
            ts, sessionMin);

    /* ── System-Wide Statistics ── */
    fprintf(fp, "SYSTEM-WIDE STATISTICS\n");
    fprintf(fp, "----------------------\n");
    fprintf(fp, "  Total Voters Arrived    : %d\n", sys->analytics.totalVotersArrived);
    fprintf(fp, "  Total Voters Processed  : %d\n", sys->analytics.totalVotersProcessed);
    fprintf(fp, "  Currently in Queues     : %d\n",
            sys->analytics.totalVotersArrived - sys->analytics.totalVotersProcessed);
    fprintf(fp, "  Duplicates Detected     : %d\n", sys->analytics.duplicatesDetected);
    fprintf(fp, "  Voters via Waitlist     : %d\n", sys->analytics.waitlistCount);
    fprintf(fp, "  Average Wait Time       : %.2f minutes\n", avgWait);
    fprintf(fp, "  Peak Booth Queue Size   : %d\n", sys->analytics.peakQueueSize);
    fprintf(fp, "  Peak Waitlist Size      : %d\n", sys->analytics.peakWaitlistSize);
    fprintf(fp, "\n");

    /* ── Per-Booth Table ── */
    fprintf(fp, "PER-BOOTH STATISTICS\n");
    fprintf(fp, "--------------------\n");
    fprintf(fp, "  %-6s  %-20s  %-6s  %-10s  %-8s  %-5s  %-7s\n",
            "Booth", "Officer", "Status", "Processed", "AvgWait", "PeakQ", "Effic%");
    fprintf(fp, "  %-6s  %-20s  %-6s  %-10s  %-8s  %-5s  %-7s\n",
            "-----", "-------", "------", "---------", "-------", "-----", "------");

    for (i = 0; i < sys->numBooths; i++) {
        double bAvgWait = 0.0;
        if (sys->booths[i].stats.votersProcessed > 0) {
            bAvgWait = sys->booths[i].stats.totalWaitTime
                     / sys->booths[i].stats.votersProcessed;
        }

        /* Efficiency: processed / (processed + queue) * 100 */
        {
            int p  = sys->booths[i].stats.votersProcessed;
            int q  = queueSize(&sys->booths[i].queue);
            effic  = (p + q > 0) ? ((double)p / (p + q)) * 100.0 : 0.0;
        }

        fprintf(fp, "  %-6d  %-20s  %-6s  %-10d  %-8.1f  %-5d  %-6.1f%%\n",
                sys->booths[i].boothID,
                sys->booths[i].officerName,
                sys->booths[i].isOpen ? "OPEN" : "CLOSED",
                sys->booths[i].stats.votersProcessed,
                bAvgWait,
                sys->booths[i].stats.peakQueueSize,
                effic);
    }

    /* ── Recommendations ── */
    fprintf(fp, "\nRECOMMENDATIONS\n");
    fprintf(fp, "---------------\n");
    if (sys->analytics.duplicatesDetected > 5) {
        fprintf(fp, "  ! High duplicate count (%d). Verify voter ID issuance process.\n",
                sys->analytics.duplicatesDetected);
    }
    if (avgWait > 15.0) {
        fprintf(fp, "  ! Average wait time (%.1f min) is high. Consider adding more booths.\n",
                avgWait);
    }
    if (sys->analytics.peakWaitlistSize > 10) {
        fprintf(fp, "  ! Waitlist peaked at %d voters. Increase booth capacity.\n",
                sys->analytics.peakWaitlistSize);
    }
    if (sys->analytics.duplicatesDetected == 0 && avgWait < 10.0) {
        fprintf(fp, "  System performed efficiently. No major issues detected.\n");
    }

    fprintf(fp,
            "\n============================================================\n"
            "                      END OF REPORT\n"
            "============================================================\n\n");

    fclose(fp);
    printf("  [REPORT] Report saved to: %s\n", REPORT_PATH);
}

/* ──────────────────────────────────────────────────────────
   closeLogs()
   Writes a session-end footer to system_log.txt.
   Call once just before the program exits.
   ────────────────────────────────────────────────────────── */
void closeLogs(void) {
    char ts[24];
    char line[256];

    getTimestampStr(ts, sizeof(ts));

    snprintf(line, sizeof(line),
             "SESSION END   : %s\n"
             "========================================", ts);
    writeToFile(SYSTEM_LOG_PATH, line);
}
