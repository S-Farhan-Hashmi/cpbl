
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "filehandler.h"
#include "utils.h"

static void writeToFile(const char *path, const char *line) {
    FILE *fp = fopen(path, "a");
    if (fp == NULL) {
        /* File doesnt exist */
        printf("  [WARNING] Could not open log file: %s\n", path);
        return;
    }
    fprintf(fp, "%s\n", line);
    fclose(fp);
}

void initLogs(void) {
    char  ts[24];
    char  line[256];
    FILE *fp;

    getTimestampStr(ts, sizeof(ts));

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
            "       AUTO ELECTION BOOTH QUEUE MANAGER - SESSION REPORT\n"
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

void closeLogs(void) {
    char ts[24];
    char line[256];

    getTimestampStr(ts, sizeof(ts));

    snprintf(line, sizeof(line),
             "SESSION END   : %s\n"
             "========================================", ts);
    writeToFile(SYSTEM_LOG_PATH, line);
}

/* ── Helper: write a JSON-escaped string to file ── */
static void writeJsonStr(FILE *fp, const char *s) {
    fputc('"', fp);
    for (; *s; s++) {
        switch (*s) {
            case '"':  fputs("\\\"", fp); break;
            case '\\': fputs("\\\\", fp); break;
            case '\n': fputs("\\n",  fp); break;
            case '\r': fputs("\\r",  fp); break;
            case '\t': fputs("\\t",  fp); break;
            default:   fputc(*s, fp);     break;
        }
    }
    fputc('"', fp);
}

/*
 * writeStateSnapshot()
 * --------------------
 * Serialises the full ElectionSystem to logs/state.json using plain
 * fprintf (no external JSON library — keeps dependencies at zero).
 *
 * Architecture note:
 *   The web UI is a LIVE READ-ONLY VIEW of the C application's state.
 *   The C program is the single source of truth. Flask only ever reads
 *   this file; it never modifies it. This "snapshot file" pattern is a
 *   clean, low-coupling IPC approach suitable for a college project.
 *
 * Atomicity: we write to a temp file first, then rename (atomic on
 * most OSes) so Flask never reads a half-written JSON document.
 */
void writeStateSnapshot(const ElectionSystem *sys) {
    FILE   *fp;
    int     i, j;
    int     processed;
    double  avgWait = 0.0;
    double  sessionMin;
    time_t  now = time(NULL);
    char    ts[24];
    char    tmpPath[64];

    /* Temp file to avoid partial reads by Flask */
    snprintf(tmpPath, sizeof(tmpPath), "%s.tmp", STATE_JSON_PATH);

    fp = fopen(tmpPath, "w");
    if (fp == NULL) {
        printf("  [WARNING] Cannot write state snapshot to %s\n", STATE_JSON_PATH);
        return;
    }

    processed  = sys->analytics.totalVotersProcessed;
    sessionMin = difftime(now, sys->analytics.sessionStart) / 60.0;
    if (processed > 0) {
        avgWait = sys->analytics.totalWaitTimeAll / (double)processed;
    }
    getTimestampStr(ts, sizeof(ts));

    /* ── Root object open ── */
    fprintf(fp, "{\n");
    fprintf(fp, "  \"snapshot_time\": \"%s\",\n", ts);
    fprintf(fp, "  \"num_booths\": %d,\n", sys->numBooths);

    /* ── Analytics ── */
    fprintf(fp, "  \"analytics\": {\n");
    fprintf(fp, "    \"total_arrived\":    %d,\n", sys->analytics.totalVotersArrived);
    fprintf(fp, "    \"total_processed\":  %d,\n", sys->analytics.totalVotersProcessed);
    fprintf(fp, "    \"in_queues\":        %d,\n",
            sys->analytics.totalVotersArrived - sys->analytics.totalVotersProcessed);
    fprintf(fp, "    \"duplicates\":       %d,\n", sys->analytics.duplicatesDetected);
    fprintf(fp, "    \"waitlist_total\":   %d,\n", sys->analytics.waitlistCount);
    fprintf(fp, "    \"avg_wait\":         %.2f,\n", avgWait);
    fprintf(fp, "    \"peak_queue\":       %d,\n", sys->analytics.peakQueueSize);
    fprintf(fp, "    \"peak_waitlist\":    %d,\n", sys->analytics.peakWaitlistSize);
    fprintf(fp, "    \"session_duration\": %.1f\n", sessionMin);
    fprintf(fp, "  },\n");

    /* ── Booths array ── */
    fprintf(fp, "  \"booths\": [\n");
    for (i = 0; i < sys->numBooths; i++) {
        const Booth     *b    = &sys->booths[i];
        const BoothStats *bs  = &b->stats;
        int   qsz    = queueSize(&b->queue);
        double bAvg  = 0.0;
        double effic = 0.0;
        int    p     = bs->votersProcessed;

        if (p > 0) {
            bAvg = bs->totalWaitTime / (double)p;
        }
        effic = (p + qsz > 0) ? ((double)p / (p + qsz)) * 100.0 : 0.0;

        fprintf(fp, "    {\n");
        fprintf(fp, "      \"booth_id\":    %d,\n", b->boothID);
        fprintf(fp, "      \"officer_name\": ");
        writeJsonStr(fp, b->officerName);
        fprintf(fp, ",\n");
        fprintf(fp, "      \"is_open\":     %s,\n", b->isOpen ? "true" : "false");
        fprintf(fp, "      \"queue_size\":  %d,\n", qsz);
        fprintf(fp, "      \"max_queue\":   %d,\n", MAX_QUEUE_SIZE);
        fprintf(fp, "      \"stats\": {\n");
        fprintf(fp, "        \"voters_processed\":   %d,\n", bs->votersProcessed);
        fprintf(fp, "        \"avg_wait\":           %.1f,\n", bAvg);
        fprintf(fp, "        \"peak_queue_size\":    %d,\n", bs->peakQueueSize);
        fprintf(fp, "        \"priority_processed\": %d,\n", bs->priorityProcessed);
        fprintf(fp, "        \"efficiency\":         %.1f\n",  effic);
        fprintf(fp, "      },\n");

        /* Queue contents */
        fprintf(fp, "      \"queue\": [\n");
        for (j = 0; j < qsz; j++) {
            /* Read queue without dequeuing: data[(front+j) % MAX_QUEUE_SIZE] */
            int idx = (b->queue.front + j) % MAX_QUEUE_SIZE;
            const Voter *v = &b->queue.data[idx];
            fprintf(fp, "        {\n");
            fprintf(fp, "          \"voter_id\": ");
            writeJsonStr(fp, v->voterID);
            fprintf(fp, ",\n");
            fprintf(fp, "          \"name\": ");
            writeJsonStr(fp, v->name);
            fprintf(fp, ",\n");
            fprintf(fp, "          \"priority\": %s,\n",
                    (v->priority == VOTER_PRIORITY) ? "true" : "false");
            fprintf(fp, "          \"arrival_time\": %ld,\n", (long)v->arrivalTime);
            fprintf(fp, "          \"wait_time\": %.1f,\n", v->waitTime);
            fprintf(fp, "          \"processed\": %s\n", v->processed ? "true" : "false");
            fprintf(fp, "        }%s\n", (j < qsz - 1) ? "," : "");
        }
        fprintf(fp, "      ]\n");

        fprintf(fp, "    }%s\n", (i < sys->numBooths - 1) ? "," : "");
    }
    fprintf(fp, "  ],\n");

    /* ── Waitlist ── */
    {
        int wsz = queueSize(&sys->waitlist);
        fprintf(fp, "  \"waitlist_size\": %d,\n", wsz);
        fprintf(fp, "  \"waitlist\": [\n");
        for (j = 0; j < wsz; j++) {
            int idx = (sys->waitlist.front + j) % MAX_QUEUE_SIZE;
            const Voter *v = &sys->waitlist.data[idx];
            fprintf(fp, "    {\n");
            fprintf(fp, "      \"voter_id\": ");
            writeJsonStr(fp, v->voterID);
            fprintf(fp, ",\n");
            fprintf(fp, "      \"name\": ");
            writeJsonStr(fp, v->name);
            fprintf(fp, ",\n");
            fprintf(fp, "      \"priority\": %s,\n",
                    (v->priority == VOTER_PRIORITY) ? "true" : "false");
            fprintf(fp, "      \"arrival_time\": %ld,\n", (long)v->arrivalTime);
            fprintf(fp, "      \"wait_time\": %.1f,\n", v->waitTime);
            fprintf(fp, "      \"processed\": %s\n", v->processed ? "true" : "false");
            fprintf(fp, "    }%s\n", (j < wsz - 1) ? "," : "");
        }
        fprintf(fp, "  ]\n");
    }

    /* ── Root object close ── */
    fprintf(fp, "}\n");
    fclose(fp);

    /* Atomic replace: rename temp → final */
    remove(STATE_JSON_PATH);
    if (rename(tmpPath, STATE_JSON_PATH) != 0) {
        printf("  [WARNING] Could not finalise state snapshot.\n");
    }
}
