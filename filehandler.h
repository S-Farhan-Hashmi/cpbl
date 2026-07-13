
#ifndef FILEHANDLER_H
#define FILEHANDLER_H

#include "voter.h"
#include "booth.h"

#define LOG_DIR          "logs"
#define SYSTEM_LOG_PATH  "logs/system_log.txt"
#define DUPE_LOG_PATH    "logs/duplicate_log.txt"
#define REPORT_PATH      "logs/report.txt"
#define STATE_JSON_PATH  "logs/state.json"

void initLogs(void);

void logVoterArrival(const Voter *v, int boothID);

void logVoterProcessed(const Voter *v, int boothID, double waitMin);

void logDuplicate(const Voter *v, int attemptNumber);

void generateReport(const ElectionSystem *sys);

void closeLogs(void);

/*
 * writeStateSnapshot() - Serialize the full ElectionSystem state to
 * logs/state.json so the Flask web dashboard can display live data.
 * Call this after every state-changing action in the main menu loop.
 *
 * NOTE: The web UI is a live read-only view of the C application's
 * state. Flask never writes to this file — only the C program does.
 */
void writeStateSnapshot(const ElectionSystem *sys);

#endif 
