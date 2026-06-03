/*
 * ============================================================
 *  filehandler.h  —  File I/O & Logging Module (Header)
 *  AUTO ELECTION BOOTH QUEUE MANAGER
 * ============================================================
 *
 *  Three output files are managed:
 *    1. logs/system_log.txt   — every voter arrival & processing event
 *    2. logs/duplicate_log.txt— every rejected duplicate voter attempt
 *    3. logs/report.txt       — end-of-session analytics summary
 *
 *  All files are opened in APPEND mode so multiple runs
 *  accumulate history.  A session header is written at startup.
 *
 *  Why append mode?
 *    - Realistic: real election logs must not be overwritten.
 *    - Educational: shows difference between "w" and "a" modes.
 * ============================================================
 */

#ifndef FILEHANDLER_H
#define FILEHANDLER_H

#include "voter.h"
#include "booth.h"

/* ─────────────────────────────────────────────
   LOG FILE PATHS
   ───────────────────────────────────────────── */
#define LOG_DIR          "logs"
#define SYSTEM_LOG_PATH  "logs/system_log.txt"
#define DUPE_LOG_PATH    "logs/duplicate_log.txt"
#define REPORT_PATH      "logs/report.txt"

/* ─────────────────────────────────────────────
   FUNCTION DECLARATIONS
   ───────────────────────────────────────────── */

/*
 * initLogs()
 * Creates the logs/ directory marker file if it doesn't exist,
 * then writes a session-start header to system_log.txt and
 * duplicate_log.txt.
 * Call once at program startup.
 */
void initLogs(void);

/*
 * logVoterArrival()
 * Writes a line to system_log.txt when a voter is assigned
 * to a booth or the waitlist.
 * Format: [TIMESTAMP] ARRIVE | ID | Name | Priority | Booth/Waitlist
 */
void logVoterArrival(const Voter *v, int boothID);

/*
 * logVoterProcessed()
 * Writes a line to system_log.txt when a voter finishes voting.
 * Format: [TIMESTAMP] VOTED  | ID | Name | Booth | WaitTime(min)
 */
void logVoterProcessed(const Voter *v, int boothID, double waitMin);

/*
 * logDuplicate()
 * Writes a line to duplicate_log.txt when a duplicate is detected.
 * Format: [TIMESTAMP] DUPLICATE | ID | Name | Attempt#
 */
void logDuplicate(const Voter *v, int attemptNumber);

/*
 * generateReport()
 * Writes a full analytics report to logs/report.txt.
 * Includes:
 *   - Session start/end times
 *   - Total voters, processed, duplicates
 *   - Per-booth table (processed, avg wait, peak queue, efficiency)
 *   - Overall average wait time
 *   - Peak system queue sizes
 */
void generateReport(const ElectionSystem *sys);

/*
 * closeLogs()
 * Writes a session-end footer to system_log.txt.
 * Call once before program exits.
 */
void closeLogs(void);

#endif /* FILEHANDLER_H */
