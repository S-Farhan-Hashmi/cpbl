
#ifndef FILEHANDLER_H
#define FILEHANDLER_H

#include "voter.h"
#include "booth.h"

/* ── Log / report file paths ── */
#define LOG_DIR          "logs"
#define SYSTEM_LOG_PATH  "logs/system_log.txt"
#define DUPE_LOG_PATH    "logs/duplicate_log.txt"
#define REPORT_PATH      "logs/report.txt"

/* ── Persistence file paths ── */
#define SAVE_PATH        "logs/session_save.json"
#define REPLAY_LOG_PATH  "logs/replay_log.txt"

/* ── Original logging functions ── */
void initLogs(void);
void logVoterArrival(const Voter *v, int boothID);
void logVoterProcessed(const Voter *v, int boothID, double waitMin);
void logDuplicate(const Voter *v, int attemptNumber);
void generateReport(const ElectionSystem *sys);
void closeLogs(void);

/* ── Replay event logging ──
 * Appends one line to the replay log with an auto-incrementing sequence
 * number.  eventType is a short tag (e.g. "ARRIVE", "VOTED", "TICK").
 * detail is any additional freeform text to record.
 */
void logReplayEvent(const char *eventType, const char *detail);

/* ── Session persistence ──
 * saveSession  : serialise full ElectionSystem to SAVE_PATH (text/JSON-style).
 * loadSession  : deserialise from SAVE_PATH and overwrite *sys.
 *                Returns 1 on success, 0 on failure.
 */
int saveSession(const ElectionSystem *sys);
int loadSession(ElectionSystem *sys);

/* ── Replay playback ──
 * Opens REPLAY_LOG_PATH and steps through every recorded event,
 * printing each one and waiting for the user to press ENTER.
 */
void replaySession(void);

#endif /* FILEHANDLER_H */
