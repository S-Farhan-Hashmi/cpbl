
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>
#include "booth.h"
#include "utils.h"
#include "analytics.h"
#include "filehandler.h"

/* Probability (out of 100) that a simulated voter is a priority voter */
#define PRIORITY_PROBABILITY 25

/* ─────────────────────────────────────────────────────────────
 *  Arrival rate profiles
 *
 *  Each profile defines a lambda (average voters per round) for
 *  three phases of the election day:
 *    phase 0 : rounds 1-3  (opening period)
 *    phase 1 : rounds 4-6  (midday)
 *    phase 2 : rounds 7-9  (afternoon / evening)
 *    phase 3 : round  10   (closing)
 * ───────────────────────────────────────────────────────────── */
typedef struct {
    const char *name;          /* Profile display name           */
    const char *description;   /* One-line description           */
    double      lambda[4];     /* lambda per phase               */
} ArrivalProfile;

static const ArrivalProfile PROFILES[] = {
    {
        "Steady Flow",
        "Uniform moderate arrivals throughout the day",
        { 4.0, 4.0, 4.0, 1.0 }
    },
    {
        "Morning Rush",
        "High early arrivals, quiet midday, moderate afternoon",
        { 9.0, 2.0, 5.0, 0.5 }
    },
    {
        "Evening Rush",
        "Quiet opening, moderate midday, heavy late arrivals",
        { 2.0, 4.0, 9.0, 0.5 }
    },
    {
        "Custom",
        "You set a single base lambda applied uniformly",
        { 0.0, 0.0, 0.0, 0.0 }   /* filled in at runtime */
    }
};

#define NUM_PROFILES 4

/* ─────────────────────────────────────────────────────────────
 *  Poisson sampler (Knuth algorithm)
 *
 *  Returns a random integer drawn from Poisson(lambda).
 *  For lambda values up to ~700 the product-of-uniforms method
 *  is numerically stable and requires no special-function support.
 *
 *  Algorithm:
 *    Let L = e^{-lambda}.
 *    k = 0, p = 1.
 *    Repeat: k++, p *= Uniform(0,1)
 *    Until p <= L.
 *    Return k - 1.
 * ───────────────────────────────────────────────────────────── */
static int poissonArrivals(double lambda) {
    double L, p;
    int    k;

    if (lambda <= 0.0) return 0;

    L = exp(-lambda);
    k = 0;
    p = 1.0;

    do {
        k++;
        /* rand() / (RAND_MAX + 1.0) gives Uniform(0, 1) exclusive of 0 */
        p *= (rand() + 1.0) / ((double)RAND_MAX + 2.0);
    } while (p > L);

    return k - 1;
}

/*
 * exponentialInterArrival — returns a random inter-arrival time in seconds
 * drawn from Exponential(lambda), using the inverse-CDF transform:
 *   T = -ln(U) / lambda,  U ~ Uniform(0, 1)
 *
 * This is the exact inter-arrival time distribution for a Poisson process.
 * Not used for dispatch logic but included here for logging/demonstration.
 */
static double exponentialInterArrival(double lambda) {
    double u;
    if (lambda <= 0.0) return 0.0;
    /* Avoid log(0): use (rand()+1) to guarantee u > 0 */
    u = (rand() + 1.0) / ((double)RAND_MAX + 2.0);
    return -log(u) / lambda;
}

/* ─────────────────────────────────────────────────────────────
 *  Profile selection menu
 * ───────────────────────────────────────────────────────────── */
static ArrivalProfile selectArrivalProfile(void) {
    int           choice;
    double        customLambda;
    ArrivalProfile selected;
    int           i;

    printf("\n  Select an arrival rate profile:\n");
    for (i = 0; i < NUM_PROFILES; i++) {
        printf("  [%d] %-16s — %s\n", i + 1,
               PROFILES[i].name, PROFILES[i].description);
    }
    printf("\n  Choice [1-%d]: ", NUM_PROFILES);

    if (scanf("%d", &choice) != 1 || choice < 1 || choice > NUM_PROFILES) {
        choice = 1;
        printf("  Invalid input. Defaulting to '%s'.\n", PROFILES[0].name);
    }
    clearInputBuffer();

    selected = PROFILES[choice - 1];

    if (choice == NUM_PROFILES) {
        /* Custom — let user enter a base lambda */
        printf("  Enter base lambda (avg voters/round) [1.0-20.0]: ");
        if (scanf("%lf", &customLambda) != 1 ||
            customLambda < 0.5 || customLambda > 30.0) {
            customLambda = 5.0;
            printf("  Invalid input. Defaulting to lambda=5.0\n");
        }
        clearInputBuffer();

        selected.lambda[0] = customLambda;
        selected.lambda[1] = customLambda;
        selected.lambda[2] = customLambda;
        selected.lambda[3] = customLambda * 0.3;  /* Closing trickle */
    }

    printf("\n  Profile selected: %s\n", selected.name);
    printf("  Lambdas => Phase1(R1-3): %.1f | Phase2(R4-6): %.1f"
           " | Phase3(R7-9): %.1f | Closing(R10): %.1f\n\n",
           selected.lambda[0], selected.lambda[1],
           selected.lambda[2], selected.lambda[3]);

    return selected;
}

/* ─────────────────────────────────────────────────────────────
 *  Voter generation
 * ───────────────────────────────────────────────────────────── */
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

/* ─────────────────────────────────────────────────────────────
 *  Batch simulation
 * ───────────────────────────────────────────────────────────── */
void runSimulation(ElectionSystem *sys, int count) {
    int    i;
    Voter  v;
    int    result;
    int    assigned   = 0;
    int    waitlisted = 0;
    int    duplicates = 0;
    int    full       = 0;
    double lambda;
    int    poissonCount;
    char   detail[64];

    /* Let user configure lambda for the batch */
    printf("\n  Enter average arrival rate lambda (voters per batch tick) [0.5-20.0]\n");
    printf("  (Press ENTER to use default 5.0): ");
    {
        char buf[32];
        if (fgets(buf, sizeof(buf), stdin) != NULL && buf[0] != '\n') {
            lambda = atof(buf);
            if (lambda < 0.5 || lambda > 20.0) lambda = 5.0;
        } else {
            lambda = 5.0;
        }
    }

    printf("\n  [SIM] Starting batch simulation: %d voters (lambda=%.1f)...\n\n",
           count, lambda);

    snprintf(detail, sizeof(detail), "count=%d lambda=%.1f", count, lambda);
    logReplayEvent("BATCH_SIM_START", detail);

    /* Use Poisson to decide how many actually arrive in sub-batches */
    i = 0;
    while (i < count) {
        poissonCount = poissonArrivals(lambda);
        if (poissonCount == 0) poissonCount = 1; /* At least one per tick */
        if (i + poissonCount > count) poissonCount = count - i;

        while (poissonCount-- > 0 && i < count) {
            v      = generateRandomVoter();
            result = assignVoter(sys, v);
            i++;

            switch (result) {
                case  1: assigned++;   break;
                case  2: waitlisted++; break;
                case  0: duplicates++; break;
                case -1: full++;       break;
            }
        }
    }

    /* Print summary */
    printf("\n  ── Batch Simulation Complete ──\n");
    printf("  Voters generated      : %d\n", count);
    printf("  Assigned to booth     : %d\n", assigned);
    printf("  Placed in waitlist    : %d\n", waitlisted);
    printf("  Duplicates rejected   : %d\n", duplicates);
    printf("  System full (dropped) : %d\n\n", full);

    /* Show inter-arrival time sample for educational display */
    printf("  [INFO] Sample inter-arrival times at lambda=%.1f:\n", lambda);
    {
        int s;
        for (s = 0; s < 5; s++) {
            printf("    Voter %d: %.2f seconds between arrivals\n",
                   s + 1, exponentialInterArrival(lambda));
        }
    }
    printf("\n");
}

/* ─────────────────────────────────────────────────────────────
 *  Interactive simulation with Poisson arrivals
 * ───────────────────────────────────────────────────────────── */
void runInteractiveSimulation(ElectionSystem *sys) {
    ArrivalProfile profile;
    int            round;
    int            count;
    int            i;
    double         currentLambda;
    double         interArrival;
    Voter          v;
    char           input[4];
    char           detail[64];

    /* Phase labels for display */
    static const char *PHASE_LABELS[] = {
        "Opening Rush",      /* rounds 1-3  : phase 0 */
        "Midday Lull",       /* rounds 4-6  : phase 1 */
        "Afternoon Peak",    /* rounds 7-9  : phase 2 */
        "Evening Closing"    /* round  10   : phase 3 */
    };

    printf("\n");
    printBanner("INTERACTIVE ELECTION DAY SIMULATION");
    printf("  Simulating a full election day in 10 rounds.\n");
    printf("  Voter arrivals follow a Poisson process (configurable lambda).\n\n");

    /* Let user pick an arrival profile */
    profile = selectArrivalProfile();

    printf("  Press ENTER after each round to continue, or 'q' to stop.\n\n");

    logReplayEvent("SIM_INTERACTIVE_START", profile.name);

    for (round = 0; round < 10; round++) {
        int phaseIdx;

        /* Determine current phase */
        if      (round < 3)  phaseIdx = 0;
        else if (round < 6)  phaseIdx = 1;
        else if (round < 9)  phaseIdx = 2;
        else                 phaseIdx = 3;

        currentLambda = profile.lambda[phaseIdx];

        printf("\n");
        printSeparator('-', 60);
        printf("  ROUND %d — %s (lambda=%.1f)\n",
               round + 1, PHASE_LABELS[phaseIdx], currentLambda);
        printSeparator('-', 60);

        /* ── Poisson-sampled arrival count for this round ── */
        count = poissonArrivals(currentLambda);

        snprintf(detail, sizeof(detail), "round=%d lambda=%.1f arrivals=%d",
                 round + 1, currentLambda, count);
        logReplayEvent("ROUND_START", detail);

        if (count > 0) {
            printf("  %d voter(s) arriving this round (Poisson, lambda=%.1f):\n\n",
                   count, currentLambda);

            for (i = 0; i < count; i++) {
                v = generateRandomVoter();

                /* Show simulated inter-arrival time for realism */
                interArrival = exponentialInterArrival(currentLambda);
                printf("    [+%.1f sec] ", interArrival);

                assignVoter(sys, v);
            }
        } else {
            printf("  No arrivals this round (Poisson gave 0 for lambda=%.1f).\n",
                   currentLambda);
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
                logReplayEvent("SIM_STOPPED", "user_quit");
                break;
            }
        }
    }

    logReplayEvent("SIM_INTERACTIVE_END", profile.name);

    printf("\n");
    printSeparator('=', 60);
    printf("  SIMULATION COMPLETE\n");
    printSeparator('=', 60);
    printf("  Use the Analytics Dashboard to see full results.\n\n");
}
