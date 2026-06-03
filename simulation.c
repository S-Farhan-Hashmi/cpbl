/*
 * ============================================================
 *  simulation.c  —  Automatic Simulation Engine
 *  AUTO ELECTION BOOTH QUEUE MANAGER
 * ============================================================
 *
 *  Simulates a realistic election-day voter rush using rand().
 *
 *  Two simulation modes are available:
 *
 *    1. BATCH SIMULATION  — runSimulation(N)
 *       Instantly generates N random voters and assigns all of
 *       them to the system. Queues build up naturally.
 *       Good for testing load balancing and overflow.
 *
 *    2. INTERACTIVE SIMULATION — runInteractiveSimulation()
 *       Runs in "rounds". Each round:
 *         a. Generate a wave of random voters (simulating a rush).
 *         b. Process one voter per booth (one tick).
 *         c. Show current status.
 *         d. Wait for user to press Enter to continue or q to quit.
 *       This makes the queue dynamics visible step-by-step.
 *
 *  Rush simulation parameters:
 *    - Morning rush (rounds 1-3):   high arrival rate (5-8 voters/round)
 *    - Midday lull  (rounds 4-6):   low arrival rate  (1-3 voters/round)
 *    - Afternoon rush (rounds 7-9): medium rate        (3-6 voters/round)
 *    - Evening closing (round 10):  stop arrivals, drain all queues
 *
 *  Priority voter probability: 25% of all arrivals are priority voters.
 * ============================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "booth.h"
#include "utils.h"
#include "analytics.h"

/* Probability (out of 100) that a simulated voter is a priority voter */
#define PRIORITY_PROBABILITY 25

/* ──────────────────────────────────────────────────────────
   generateRandomVoter()
   Creates a Voter struct with randomised fields:
     • voterID   — random "VTxxxxxx" string
     • name      — random first + last name
     • priority  — VOTER_PRIORITY with PRIORITY_PROBABILITY% chance
     • arrivalTime — current time (set at creation)
     • processed — 0 (not yet voted)
   ────────────────────────────────────────────────────────── */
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

/* ──────────────────────────────────────────────────────────
   runSimulation()
   Batch-adds 'count' randomly generated voters to the system.
   
   Each voter is generated and immediately sent through
   assignVoter(), which handles:
     • Duplicate detection
     • Load balancing
     • Waitlist overflow
   
   After all voters are added, a summary is printed showing
   how the queues filled up.
   
   Parameters:
     sys   — pointer to the election system
     count — number of random voters to generate
   ────────────────────────────────────────────────────────── */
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

/* ──────────────────────────────────────────────────────────
   runInteractiveSimulation()
   Step-by-step simulation of a full election day.
   
   Uses a 10-round structure that mimics realistic voter traffic:
     Rounds 1-3:  Morning rush  (high rate)
     Rounds 4-6:  Midday lull   (low rate)
     Rounds 7-9:  Afternoon peak (medium rate)
     Round  10:   Evening drain  (no new arrivals, flush queues)
   
   In each round:
     1. Print round header.
     2. Generate a wave of voters (random count based on round).
     3. Assign all of them via assignVoter().
     4. Print current booth status.
     5. Process one voter per open booth (one tick).
     6. Print updated status.
     7. Wait for user to press Enter.
   ────────────────────────────────────────────────────────── */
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
            printf("  ROUND %d — Morning Rush (high arrivals)\n", round + 1);
        else if (round < 6)
            printf("  ROUND %d — Midday Lull (low arrivals)\n", round + 1);
        else if (round < 9)
            printf("  ROUND %d — Afternoon Peak\n", round + 1);
        else
            printf("  ROUND %d — Evening Closing (no new arrivals)\n", round + 1);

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
