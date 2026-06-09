

#ifndef VOTER_H
#define VOTER_H

#include <time.h>   /* time_t */

#define MAX_BOOTHS        5      /* Number of physical voting booths          */
#define MAX_QUEUE_SIZE   20      /* Maximum voters per booth queue             */
#define MAX_WAITLIST    100      /* Central overflow waitlist capacity          */
#define MAX_VOTERS      500      /* Maximum unique voters in one session        */
#define MAX_NAME_LEN     50      /* Maximum characters in a voter's name        */
#define MAX_ID_LEN       12      /* Maximum characters in a voter ID string     */
#define HASH_SIZE      1009      /* Hash table bucket count (prime for spread)  */
#define HASH_CHAIN_MAX   10      /* Max chain length per bucket (static pool)   */
#define OFFICER_NAME_LEN 40      /* Maximum length of booth officer name        */

#define TRUE  1
#define FALSE 0

typedef enum {
    VOTER_NORMAL   = 0,   /* Regular voter — goes to rear of queue   */
    VOTER_PRIORITY = 1    /* Senior / disabled / pregnant — priority  */
} VoterType;


typedef struct {
    char     voterID[MAX_ID_LEN];  /* Unique 8-digit alphanumeric ID          */
    char     name[MAX_NAME_LEN];   /* Full name of the voter                  */
    VoterType priority;            /* VOTER_PRIORITY or VOTER_NORMAL           */
    time_t   arrivalTime;          /* Unix timestamp when voter arrived        */
    int      assignedBooth;        /* Booth index (0-based); -1 = waitlist     */
    double   waitTime;             /* Minutes waited before voting (computed)  */
    int      processed;            /* 1 = voted and left; 0 = still in system  */
} Voter;

typedef struct {
    int    totalVotersArrived;   /* Count of all unique arrivals              */
    int    totalVotersProcessed; /* Count who have voted and left             */
    int    duplicatesDetected;   /* Count of rejected duplicate attempts      */
    int    waitlistCount;        /* How many voters went through waitlist      */
    double totalWaitTimeAll;     /* Sum of wait times for avg calculation      */
    int    peakQueueSize;        /* Highest total queue length ever recorded   */
    int    peakWaitlistSize;     /* Highest waitlist length ever recorded      */
    time_t sessionStart;         /* When the system was initialised            */
} Analytics;

#endif 
