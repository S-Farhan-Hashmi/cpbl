
#ifndef FILEHANDLER_H
#define FILEHANDLER_H

#include "voter.h"
#include "booth.h"

#define LOG_DIR          "logs"
#define SYSTEM_LOG_PATH  "logs/system_log.txt"
#define DUPE_LOG_PATH    "logs/duplicate_log.txt"
#define REPORT_PATH      "logs/report.txt"

void initLogs(void);

void logVoterArrival(const Voter *v, int boothID);

void logVoterProcessed(const Voter *v, int boothID, double waitMin);

void logDuplicate(const Voter *v, int attemptNumber);

void generateReport(const ElectionSystem *sys);

void closeLogs(void);

#endif 
