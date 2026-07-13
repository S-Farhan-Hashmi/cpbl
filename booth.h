

#ifndef BOOTH_H
#define BOOTH_H

#include "voter.h"
#include "queue.h"
#include "priorityheap.h"


typedef struct {
    int    votersProcessed;    /* Total voters who voted at this booth         */
    double totalWaitTime;      /* Sum of all wait times (for average calc)     */
    int    peakQueueSize;      /* Highest number of voters in queue at once    */
    int    priorityProcessed;  /* Count of priority voters processed here      */
} BoothStats;


typedef struct {
    int        boothID;                    /* Unique identifier (1-based display) */
    char       officerName[OFFICER_NAME_LEN]; /* Name of presiding officer       */
    int        isOpen;                     /* 1 = accepting voters; 0 = closed    */
    Queue      queue;                      /* This booth's voter queue            */
    BoothStats stats;                      /* Performance metrics                 */
} Booth;

typedef struct {
    Booth        booths[MAX_BOOTHS];    /* Array of all booths in the system     */
    int          numBooths;             /* How many booths are configured         */
    Queue        waitlist;              /* Central overflow queue                 */
    Analytics    analytics;             /* System-wide statistics                  */
    PriorityHeap priorityHeap;         /* Global min-heap for priority voters    */
} ElectionSystem;

/* Initialise the full ElectionSystem (booths, queues, analytics) */
void initSystem(ElectionSystem *sys, int numBooths);

/* Set a booth's status to OPEN */
void openBooth(ElectionSystem *sys, int boothIndex);

/* Set a booth's status to CLOSED */
void closeBooth(ElectionSystem *sys, int boothIndex);

int findBestBooth(const ElectionSystem *sys);

int assignVoter(ElectionSystem *sys, Voter v);

int processBooth(ElectionSystem *sys, int boothIndex);

void processAllBooths(ElectionSystem *sys);

void drainWaitlist(ElectionSystem *sys);

/* Display a status summary of all booths (IDs, officer, queue size) */
void displayAllBooths(const ElectionSystem *sys);

#endif /* BOOTH_H */
