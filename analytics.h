
#ifndef ANALYTICS_H
#define ANALYTICS_H

#include "booth.h"

void showDashboard(const ElectionSystem *sys);

void showSystemSummary(const ElectionSystem *sys);

void showBoothStats(const ElectionSystem *sys);

double calculateEfficiency(const Booth *booth);

void showAllQueues(const ElectionSystem *sys);

#endif /* ANALYTICS_H */
