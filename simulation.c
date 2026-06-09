
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "booth.h"
#include "utils.h"
#include "analytics.h"

/* Probability (out of 100) that a simulated voter is a priority voter */
#define PRIORITY_PROBABILITY 25

Voter generateRandomVoter(void) {
    Voter v;

    /* Generate unique-ish random ID */
    generateRandomVoterID(v.voterID);

    /* Generate a random human name */
    generateRandomName(v.name);

    /* Assign priority based on probability */
    v.priority = (rand() % 100 < PRIORITY_PROBABILITY)
                 ? VOTER_PRIORITY
                 : VOTER_NORMAL;

    /* Record arrival time as current moment */
    v.arrivalTime   = time(NULL);
    v.assignedBooth = -1;
    v.waitTime      = 0.0;
    v.processed     = 0;

    return v;
}

void runSimulation(ElectionSystem *sys, int count) {
    int   i;
    Voter v;
    int   result;
    int   assigned  = 0;
    int   waitlisted = 0;
    int   duplicates = 0;
    int   full       = 0;

    printf("\n  [SIM] Starting batch simulation: %d voters...\n\n", count);

    for (i = 0; i < count; i++) {
        v      = generateRandomVoter();
        result = assignVoter(sys, v);

        switch (result) {
            case  1: assigned++;   break;
            case  2: waitlisted++; break;
            case  0: duplicates++; break;
            case -1: full++;       break;
        }
    }

    /* Print summary */
    printf("\n  ── Batch Simulation Complete ──\n");
    printf("  Voters generated : %d\n", count);
    printf("  Assigned to booth: %d\n", assigned);
    printf("  Placed in waitlist: %d\n", waitlisted);
    printf("  Duplicates rejected: %d\n", duplicates);
    printf("  System full (dropped): %d\n\n", full);
}

void runInteractiveSimulation(ElectionSystem *sys) {
    /*
     * arrivalsPerRound[i] = number of voters arriving in round i+1.
     * Adjust these to change the "rush" intensity.
     */
    int arrivalsPerRound[10] = {7, 8, 6, 2, 3, 1, 5, 6, 4, 0};
    int round;
    int i;
    int count;
    Voter v;
    char  input[4];

    printf("\n");
    printBanner("INTERACTIVE ELECTION DAY SIMULATION");
    printf("  Simulating a full election day in 10 rounds.\n");
    printf("  Press ENTER after each round to continue, or 'q' to stop.\n\n");

    for (round = 0; round < 10; round++) {
        printf("\n");
        printSeparator('-', 60);

        /* Describe the time of day */
        if (round < 3)
            printf("  ROUND %d - Morning Rush (high arrivals)\n", round + 1);
        else if (round < 6)
            printf("  ROUND %d - Midday Lull (low arrivals)\n", round + 1);
        else if (round < 9)
            printf("  ROUND %d - Afternoon Peak\n", round + 1);
        else
            printf("  ROUND %d - Evening Closing (no new arrivals)\n", round + 1);

        printSeparator('-', 60);

        count = arrivalsPerRound[round];

        /* Generate and assign new voters for this round */
        if (count > 0) {
            printf("  %d voter(s) arriving this round:\n\n", count);
            for (i = 0; i < count; i++) {
                v = generateRandomVoter();
                assignVoter(sys, v);
            }
        } else {
            printf("  No new arrivals this round.\n");
        }

        /* Show current booth status after arrivals */
        printLabel("Current Booth Status After Arrivals");
        displayAllBooths(sys);

        /* Process one voter per booth (one time tick) */
        processAllBooths(sys);

        /* Show updated status after processing */
        printLabel("Status After Processing");
        displayAllBooths(sys);

        /* Wait for user input before next round */
        printf("\n  Press ENTER to continue to next round (or 'q' + ENTER to stop): ");
        if (fgets(input, sizeof(input), stdin) != NULL) {
            if (input[0] == 'q' || input[0] == 'Q') {
                printf("  [SIM] Simulation stopped by user at round %d.\n", round + 1);
                break;
            }
        }
    }

    printf("\n");
    printSeparator('=', 60);
    printf("  SIMULATION COMPLETE\n");
    printSeparator('=', 60);
    printf("  Use the Analytics Dashboard to see full results.\n\n");
}
