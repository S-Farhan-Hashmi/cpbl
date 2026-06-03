/*
 * ============================================================
 *  analytics.h  —  Analytics Dashboard (Header)
 *  AUTO ELECTION BOOTH QUEUE MANAGER
 * ============================================================
 */

#ifndef ANALYTICS_H
#define ANALYTICS_H

#include "booth.h"

/*
 * showDashboard()
 * Prints the full analytics dashboard to the console.
 * Includes: system summary, per-booth table, efficiency metrics.
 */
void showDashboard(const ElectionSystem *sys);

/*
 * showSystemSummary()
 * Prints the top-level system-wide statistics:
 *   Total voters arrived, processed, duplicates, waitlist count,
 *   overall average wait time, peak queue/waitlist sizes.
 */
void showSystemSummary(const ElectionSystem *sys);

/*
 * showBoothStats()
 * Prints the per-booth statistics table:
 *   Booth ID | Officer | Processed | Avg Wait | Peak Queue | Efficiency%
 */
void showBoothStats(const ElectionSystem *sys);

/*
 * calculateEfficiency()
 * Returns a 0-100 efficiency score for a booth.
 * Formula: (votersProcessed / (votersProcessed + queueSize)) * 100
 * A higher score means the booth processed more relative to backlog.
 */
double calculateEfficiency(const Booth *booth);

/*
 * showAllQueues()
 * Calls displayQueue() for every booth and the waitlist.
 * Useful for seeing the current state of the whole system.
 */
void showAllQueues(const ElectionSystem *sys);

#endif /* ANALYTICS_H */
