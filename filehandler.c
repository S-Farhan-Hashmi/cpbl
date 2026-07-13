
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "filehandler.h"
#include "utils.h"

/* ─────────────────────────────────────────────────────────────
 *  Internal helpers
 * ───────────────────────────────────────────────────────────── */

static void writeToFile(const char *path, const char *line) {
    FILE *fp = fopen(path, "a");
    if (fp == NULL) {
        printf("  [WARNING] Could not open log file: %s\n", path);
        return;
    }
    fprintf(fp, "%s\n", line);
    fclose(fp);
}

/* ─────────────────────────────────────────────────────────────
 *  Log initialisation & session markers
 * ───────────────────────────────────────────────────────────── */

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

    /* ── replay_log.txt session header ── */
    snprintf(line, sizeof(line),
             "\n########################################\n"
             "REPLAY SESSION START : %s\n"
             "########################################", ts);
    writeToFile(REPLAY_LOG_PATH, line);

    printf("  [LOGS] Logging initialised. Files: %s, %s, %s\n\n",
           SYSTEM_LOG_PATH, DUPE_LOG_PATH, REPORT_PATH);
}

void closeLogs(void) {
    char ts[24];
    char line[256];

    getTimestampStr(ts, sizeof(ts));

    snprintf(line, sizeof(line),
             "SESSION END   : %s\n"
             "========================================", ts);
    writeToFile(SYSTEM_LOG_PATH, line);

    snprintf(line, sizeof(line),
             "########################################\n"
             "REPLAY SESSION END : %s\n"
             "########################################", ts);
    writeToFile(REPLAY_LOG_PATH, line);
}

/* ─────────────────────────────────────────────────────────────
 *  Standard event logging
 * ───────────────────────────────────────────────────────────── */

void logVoterArrival(const Voter *v, int boothID) {
    char ts[24];
    char line[256];
    char destination[32];

    getTimestampStr(ts, sizeof(ts));

    if (boothID == -2) {
        snprintf(destination, sizeof(destination), "PRIORITY-HEAP");
    } else if (boothID == -1) {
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

/* ─────────────────────────────────────────────────────────────
 *  Replay event logging
 * ───────────────────────────────────────────────────────────── */

void logReplayEvent(const char *eventType, const char *detail) {
    /*
     * We keep a static sequence counter that persists across calls.
     * Each call gets the next sequence number so the replay log is
     * fully ordered and uniquely numbered.
     */
    static int seqNum = 0;
    char ts[24];
    char line[512];

    seqNum++;
    getTimestampStr(ts, sizeof(ts));

    snprintf(line, sizeof(line),
             "SEQ:%04d | [%s] | %-16s | %s",
             seqNum, ts, eventType, detail);

    writeToFile(REPLAY_LOG_PATH, line);
}

/* ─────────────────────────────────────────────────────────────
 *  Session persistence — Save
 * ───────────────────────────────────────────────────────────── */

/*
 * saveSession — writes a human-readable, line-delimited text dump of the
 * full ElectionSystem to SAVE_PATH.
 *
 * Format (easy to parse with fscanf/fgets):
 *
 *   SAVE_VERSION 2
 *   NUM_BOOTHS <n>
 *   ANALYTICS <arrived> <processed> <dupes> <wlcount> <totalWait> <peakQ> <peakWL> <sessionStart>
 *   BOOTH <id> <isOpen> <processed> <totalWait> <peakQ> <priorityProc> <officerName>
 *   BOOTH_QUEUE_SIZE <n>
 *   VOTER <voterID> <name_url_encoded> <priority> <arrivalTime> <assignedBooth> <waitTime> <processed>
 *   ...
 *   WAITLIST_SIZE <n>
 *   VOTER ...
 *   ...
 *   HEAP_SIZE <n>
 *   VOTER ...
 *   ...
 *   END_SAVE
 *
 * Names are written with spaces replaced by '_' (underscore) for
 * simple single-token parsing, then restored on load.
 */

/* Write one voter record to the file — spaces in name -> underscores */
static void writeVoterRecord(FILE *fp, const Voter *v) {
    char safeName[MAX_NAME_LEN];
    int  i;

    strncpy(safeName, v->name, MAX_NAME_LEN - 1);
    safeName[MAX_NAME_LEN - 1] = '\0';
    for (i = 0; safeName[i] != '\0'; i++) {
        if (safeName[i] == ' ') safeName[i] = '_';
    }

    fprintf(fp, "VOTER %s %s %d %ld %d %.4f %d\n",
            v->voterID,
            safeName,
            (int)v->priority,
            (long)v->arrivalTime,
            v->assignedBooth,
            v->waitTime,
            v->processed);
}

int saveSession(const ElectionSystem *sys) {
    FILE *fp;
    int   i, j;
    int   qSz;
    Voter tmp;

    fp = fopen(SAVE_PATH, "w");
    if (fp == NULL) {
        printf("  [ERROR] Could not open save file: %s\n", SAVE_PATH);
        return 0;
    }

    fprintf(fp, "SAVE_VERSION 2\n");
    fprintf(fp, "NUM_BOOTHS %d\n", sys->numBooths);

    /* Analytics */
    fprintf(fp,
            "ANALYTICS %d %d %d %d %.4f %d %d %ld\n",
            sys->analytics.totalVotersArrived,
            sys->analytics.totalVotersProcessed,
            sys->analytics.duplicatesDetected,
            sys->analytics.waitlistCount,
            sys->analytics.totalWaitTimeAll,
            sys->analytics.peakQueueSize,
            sys->analytics.peakWaitlistSize,
            (long)sys->analytics.sessionStart);

    /* Each booth */
    for (i = 0; i < sys->numBooths; i++) {
        char safeOfficer[OFFICER_NAME_LEN];
        int  k;
        strncpy(safeOfficer, sys->booths[i].officerName, OFFICER_NAME_LEN - 1);
        safeOfficer[OFFICER_NAME_LEN - 1] = '\0';
        for (k = 0; safeOfficer[k] != '\0'; k++) {
            if (safeOfficer[k] == ' ') safeOfficer[k] = '_';
        }

        fprintf(fp, "BOOTH %d %d %d %.4f %d %d %s\n",
                sys->booths[i].boothID,
                sys->booths[i].isOpen,
                sys->booths[i].stats.votersProcessed,
                sys->booths[i].stats.totalWaitTime,
                sys->booths[i].stats.peakQueueSize,
                sys->booths[i].stats.priorityProcessed,
                safeOfficer);

        /* Queue contents */
        qSz = queueSize(&sys->booths[i].queue);
        fprintf(fp, "BOOTH_QUEUE_SIZE %d\n", qSz);
        for (j = 0; j < qSz; j++) {
            /* Read sequentially without removing (peek at offset) */
            int idx = (sys->booths[i].queue.front + j) % MAX_QUEUE_SIZE;
            tmp = sys->booths[i].queue.data[idx];
            writeVoterRecord(fp, &tmp);
        }
    }

    /* Waitlist */
    qSz = queueSize(&sys->waitlist);
    fprintf(fp, "WAITLIST_SIZE %d\n", qSz);
    for (j = 0; j < qSz; j++) {
        int idx = (sys->waitlist.front + j) % MAX_QUEUE_SIZE;
        tmp = sys->waitlist.data[idx];
        writeVoterRecord(fp, &tmp);
    }

    /* Priority heap */
    fprintf(fp, "HEAP_SIZE %d\n", sys->priorityHeap.size);
    for (j = 0; j < sys->priorityHeap.size; j++) {
        writeVoterRecord(fp, &sys->priorityHeap.data[j]);
    }

    fprintf(fp, "END_SAVE\n");
    fclose(fp);

    printf("  [SAVE] Session saved to: %s\n", SAVE_PATH);
    logReplayEvent("SAVE", SAVE_PATH);
    return 1;
}

/* ─────────────────────────────────────────────────────────────
 *  Session persistence — Load
 * ───────────────────────────────────────────────────────────── */

/* Read one VOTER line from fp into *v */
static int readVoterRecord(FILE *fp, Voter *v) {
    char tag[16];
    char safeName[MAX_NAME_LEN];
    long arrTime;
    int  pri, assignedB, proc;
    int  i;

    if (fscanf(fp, "%15s %11s %49s %d %ld %d %lf %d",
               tag,
               v->voterID,
               safeName,
               &pri,
               &arrTime,
               &assignedB,
               &v->waitTime,
               &proc) != 8) {
        return 0;
    }
    if (strcmp(tag, "VOTER") != 0) return 0;

    v->arrivalTime   = (time_t)arrTime;
    v->assignedBooth = assignedB;
    v->processed     = proc;
    v->priority      = (VoterType)pri;

    /* Restore underscores to spaces in name */
    strncpy(v->name, safeName, MAX_NAME_LEN - 1);
    v->name[MAX_NAME_LEN - 1] = '\0';
    for (i = 0; v->name[i] != '\0'; i++) {
        if (v->name[i] == '_') v->name[i] = ' ';
    }

    return 1;
}

int loadSession(ElectionSystem *sys) {
    FILE *fp;
    char  tag[32];
    int   version;
    int   numBooths;
    int   i, j, qSz;
    Voter v;
    long  sessionStartL;

    fp = fopen(SAVE_PATH, "r");
    if (fp == NULL) {
        printf("  [ERROR] No save file found at: %s\n", SAVE_PATH);
        return 0;
    }

    /* Version check */
    if (fscanf(fp, "%31s %d", tag, &version) != 2 ||
        strcmp(tag, "SAVE_VERSION") != 0 || version != 2) {
        printf("  [ERROR] Save file format mismatch. Cannot load.\n");
        fclose(fp);
        return 0;
    }

    /* Number of booths */
    if (fscanf(fp, "%31s %d", tag, &numBooths) != 2) {
        fclose(fp); return 0;
    }

    /* Rebuild system scaffolding */
    initSystem(sys, numBooths);

    /* Analytics */
    if (fscanf(fp, "%31s %d %d %d %d %lf %d %d %ld",
               tag,
               &sys->analytics.totalVotersArrived,
               &sys->analytics.totalVotersProcessed,
               &sys->analytics.duplicatesDetected,
               &sys->analytics.waitlistCount,
               &sys->analytics.totalWaitTimeAll,
               &sys->analytics.peakQueueSize,
               &sys->analytics.peakWaitlistSize,
               &sessionStartL) != 9) {
        fclose(fp); return 0;
    }
    sys->analytics.sessionStart = (time_t)sessionStartL;

    /* Each booth */
    for (i = 0; i < numBooths; i++) {
        char safeOfficer[OFFICER_NAME_LEN];
        int  k;

        if (fscanf(fp, "%31s %d %d %d %lf %d %d %39s",
                   tag,
                   &sys->booths[i].boothID,
                   &sys->booths[i].isOpen,
                   &sys->booths[i].stats.votersProcessed,
                   &sys->booths[i].stats.totalWaitTime,
                   &sys->booths[i].stats.peakQueueSize,
                   &sys->booths[i].stats.priorityProcessed,
                   safeOfficer) != 8) {
            fclose(fp); return 0;
        }
        /* Restore spaces in officer name */
        strncpy(sys->booths[i].officerName, safeOfficer, OFFICER_NAME_LEN - 1);
        sys->booths[i].officerName[OFFICER_NAME_LEN - 1] = '\0';
        for (k = 0; sys->booths[i].officerName[k] != '\0'; k++) {
            if (sys->booths[i].officerName[k] == '_')
                sys->booths[i].officerName[k] = ' ';
        }

        /* Queue voters */
        if (fscanf(fp, "%31s %d", tag, &qSz) != 2) { fclose(fp); return 0; }
        initQueue(&sys->booths[i].queue);
        for (j = 0; j < qSz; j++) {
            if (!readVoterRecord(fp, &v)) { fclose(fp); return 0; }
            enqueue(&sys->booths[i].queue, v);
            /* Rebuild hash table entry */
            if (!v.processed) hashInsert(&gHashTable, v.voterID);
        }
    }

    /* Waitlist */
    if (fscanf(fp, "%31s %d", tag, &qSz) != 2) { fclose(fp); return 0; }
    initQueue(&sys->waitlist);
    for (j = 0; j < qSz; j++) {
        if (!readVoterRecord(fp, &v)) { fclose(fp); return 0; }
        enqueue(&sys->waitlist, v);
        hashInsert(&gHashTable, v.voterID);
    }

    /* Priority heap */
    if (fscanf(fp, "%31s %d", tag, &qSz) != 2) { fclose(fp); return 0; }
    heapInit(&sys->priorityHeap);
    for (j = 0; j < qSz; j++) {
        if (!readVoterRecord(fp, &v)) { fclose(fp); return 0; }
        heapInsert(&sys->priorityHeap, v);
        hashInsert(&gHashTable, v.voterID);
    }

    fclose(fp);
    printf("  [LOAD] Session restored from: %s\n", SAVE_PATH);
    printf("  [LOAD] Booths: %d | Arrived: %d | Processed: %d | Heap: %d\n",
           sys->numBooths,
           sys->analytics.totalVotersArrived,
           sys->analytics.totalVotersProcessed,
           sys->priorityHeap.size);
    logReplayEvent("LOAD", SAVE_PATH);
    return 1;
}

/* ─────────────────────────────────────────────────────────────
 *  Replay playback
 * ───────────────────────────────────────────────────────────── */

void replaySession(void) {
    FILE *fp;
    char  line[512];
    int   seqCount = 0;
    char  input[4];

    fp = fopen(REPLAY_LOG_PATH, "r");
    if (fp == NULL) {
        printf("  [ERROR] No replay log found at: %s\n", REPLAY_LOG_PATH);
        printf("  Run a simulation first to generate replay data.\n");
        return;
    }

    printf("\n");
    printf("  ============================================================\n");
    printf("              REPLAY SESSION — STEP-BY-STEP PLAYBACK\n");
    printf("  ============================================================\n");
    printf("  Press ENTER to advance to the next event, or 'q' to quit.\n");
    printf("  ============================================================\n\n");

    while (fgets(line, sizeof(line), fp) != NULL) {
        /* Strip trailing newline for clean display */
        line[strcspn(line, "\r\n")] = '\0';

        /* Skip empty lines and section dividers */
        if (line[0] == '\0' || line[0] == '#') continue;

        /* Only show SEQ lines and headers */
        if (strncmp(line, "SEQ:", 4) == 0) {
            seqCount++;
            printf("  %s\n", line);

            printf("  [Press ENTER for next | 'q' + ENTER to quit]: ");
            if (fgets(input, sizeof(input), stdin) != NULL) {
                if (input[0] == 'q' || input[0] == 'Q') {
                    printf("\n  [REPLAY] Stopped by user after %d events.\n",
                           seqCount);
                    fclose(fp);
                    return;
                }
            }
        } else {
            /* Print section headers (REPLAY SESSION START/END) */
            printf("  %s\n", line);
        }
    }

    fclose(fp);
    printf("\n  ============================================================\n");
    printf("  [REPLAY] End of log. %d event(s) replayed.\n", seqCount);
    printf("  ============================================================\n");
}

/* ─────────────────────────────────────────────────────────────
 *  Report generation
 * ───────────────────────────────────────────────────────────── */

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
