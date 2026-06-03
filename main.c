/*
 * ============================================================
 *  main.c  —  Entry Point & Interactive Menu System
 *  AUTO ELECTION BOOTH QUEUE MANAGER
 * ============================================================
 *
 *  Program flow:
 *
 *    main()
 *      │
 *      ├─ welcomeScreen()      — print startup banner
 *      ├─ getBooth Count()     — user selects how many booths
 *      ├─ initSystem()         — initialise all state
 *      ├─ initLogs()           — create/open log files
 *      │
 *      └─ mainMenu() [loop]
 *            │
 *            ├─ [1] Add Voter Manually   → manualVoterEntry()
 *            ├─ [2] Batch Simulation     → runSimulation()
 *            ├─ [3] Interactive Day Sim  → runInteractiveSimulation()
 *            ├─ [4] Process One Tick     → processAllBooths()
 *            ├─ [5] View All Queues      → showAllQueues()
 *            ├─ [6] Analytics Dashboard  → showDashboard()
 *            ├─ [7] Generate Report      → generateReport()
 *            ├─ [8] Open/Close a Booth   → openBooth()/closeBooth()
 *            ├─ [9] Reset System         → initSystem() again
 *            └─ [0] Exit                 → closeLogs(), exit(0)
 *
 *  Design principle: main.c is only glue code.
 *  No business logic lives here — it delegates to modules.
 * ============================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Include ALL module headers */
#include "voter.h"
#include "queue.h"
#include "booth.h"
#include "utils.h"
#include "analytics.h"
#include "filehandler.h"

/* Forward declarations of functions defined later in this file */
void welcomeScreen(void);
void mainMenu(ElectionSystem *sys);
void manualVoterEntry(ElectionSystem *sys);
void boothControlMenu(ElectionSystem *sys);
int  getBoothCount(void);
void printMenuHeader(void);

/* Forward declarations for simulation functions (defined in simulation.c) */
void runSimulation(ElectionSystem *sys, int count);
void runInteractiveSimulation(ElectionSystem *sys);

/* ──────────────────────────────────────────────────────────
   main()
   Program entry point.
   
   Steps:
     1. Seed rand() with time(NULL) for true randomness.
     2. Show welcome screen.
     3. Ask user how many booths to set up.
     4. Initialise the ElectionSystem struct.
     5. Initialise log files.
     6. Enter the main menu loop.
   ────────────────────────────────────────────────────────── */
int main(void) {
    ElectionSystem sys;
    int            numBooths;

    /* Seed the random number generator ONCE at startup.
       Common mistake: seeding inside a loop gives same value each time. */
    srand((unsigned int)time(NULL));

    /* Show startup banner */
    welcomeScreen();

    /* Let the user choose number of booths */
    numBooths = getBoothCount();

    /* Initialise all system data structures */
    initSystem(&sys, numBooths);

    /* Set up log files */
    initLogs();

    printf("  System initialised with %d booth(s).\n", numBooths);
    printf("  All booths are OPEN and ready.\n\n");

    /* Enter the interactive menu loop */
    mainMenu(&sys);

    return 0;
}

/* ──────────────────────────────────────────────────────────
   welcomeScreen()
   Displays a decorative startup banner with project info.
   Uses printBanner() and printSeparator() from utils.c.
   ────────────────────────────────────────────────────────── */
void welcomeScreen(void) {
    printf("\n\n");
    printSeparator('*', 60);
    printf("*%58s*\n", "");
    printf("*%20s%-38s*\n", "", "AUTO ELECTION BOOTH QUEUE MANAGER");
    printf("*%20s%-38s*\n", "", "Console-Based Simulation System");
    printf("*%20s%-38s*\n", "", "Using C Programming & DSA");
    printf("*%58s*\n", "");
    printSeparator('*', 60);

    printf("\n");
    printf("  DSA Concepts: Queues, Hash Tables, Greedy Algorithms\n");
    printf("  Features: Multi-booth | Priority | Load Balance | Logs\n");
    printf("  Version : 1.0  |  College PBL Project\n");
    printf("\n");
    printSeparator('-', 60);
    printf("\n");
}

/* ──────────────────────────────────────────────────────────
   getBoothCount()
   Prompts the user to enter the number of voting booths.
   Validates that input is between 1 and MAX_BOOTHS.
   Returns the valid booth count.
   ────────────────────────────────────────────────────────── */
int getBoothCount(void) {
    int n;

    do {
        printf("  Enter number of voting booths to set up [1-%d]: ", MAX_BOOTHS);
        if (scanf("%d", &n) != 1) {
            n = 0; /* Force re-prompt on bad input */
        }
        clearInputBuffer();

        if (n < 1 || n > MAX_BOOTHS) {
            printf("  [ERROR] Please enter a value between 1 and %d.\n", MAX_BOOTHS);
        }
    } while (n < 1 || n > MAX_BOOTHS);

    return n;
}

/* ──────────────────────────────────────────────────────────
   printMenuHeader()
   Prints the main menu header with current system stats.
   Gives the user a quick status overview before every choice.
   ────────────────────────────────────────────────────────── */
void printMenuHeader(void) {
    printf("\n");
    printSeparator('=', 60);
    printf("  MAIN MENU — AUTO ELECTION BOOTH QUEUE MANAGER\n");
    printSeparator('=', 60);
}

/* ──────────────────────────────────────────────────────────
   mainMenu()
   The core interactive loop. Runs forever until user exits.
   Each iteration:
     1. Clears screen (optional — uses system("cls") on Windows).
     2. Prints compact status line.
     3. Prints numbered menu options.
     4. Reads user choice.
     5. Dispatches to the appropriate function.
   ────────────────────────────────────────────────────────── */
void mainMenu(ElectionSystem *sys) {
    int  choice;
    int  simCount;
    char confirm[4];

    while (1) {
        printMenuHeader();

        /* Quick status line */
        printf("  Booths: %d | Arrived: %d | Processed: %d | Waitlist: %d | Dupes: %d\n",
               sys->numBooths,
               sys->analytics.totalVotersArrived,
               sys->analytics.totalVotersProcessed,
               queueSize(&sys->waitlist),
               sys->analytics.duplicatesDetected);
        printSeparator('-', 60);

        /* Menu options */
        printf("  [1] Add Voter Manually\n");
        printf("  [2] Batch Simulation (add random voters)\n");
        printf("  [3] Interactive Election Day Simulation\n");
        printf("  [4] Process One Voting Tick (all booths)\n");
        printf("  [5] View All Queue Contents\n");
        printf("  [6] Analytics Dashboard\n");
        printf("  [7] Generate Report File\n");
        printf("  [8] Open / Close a Booth\n");
        printf("  [9] Reset System\n");
        printf("  [0] Exit\n");
        printSeparator('-', 60);

        printf("  Enter your choice: ");
        if (scanf("%d", &choice) != 1) {
            choice = -1;  /* Invalid input sentinel */
        }
        clearInputBuffer();

        switch (choice) {

            /* ── [1] Manual voter entry ── */
            case 1:
                manualVoterEntry(sys);
                break;

            /* ── [2] Batch simulation ── */
            case 2:
                printf("  Enter number of random voters to simulate [1-50]: ");
                if (scanf("%d", &simCount) != 1 || simCount < 1 || simCount > 50) {
                    simCount = 10;
                    printf("  Defaulting to 10 voters.\n");
                }
                clearInputBuffer();
                runSimulation(sys, simCount);
                break;

            /* ── [3] Interactive simulation ── */
            case 3:
                runInteractiveSimulation(sys);
                break;

            /* ── [4] Process one tick ── */
            case 4:
                processAllBooths(sys);
                printf("\n  Press ENTER to return to menu...");
                clearInputBuffer();
                break;

            /* ── [5] View all queues ── */
            case 5:
                showAllQueues(sys);
                printf("\n  Press ENTER to return to menu...");
                clearInputBuffer();
                break;

            /* ── [6] Analytics dashboard ── */
            case 6:
                showDashboard(sys);
                printf("\n  Press ENTER to return to menu...");
                clearInputBuffer();
                break;

            /* ── [7] Generate report file ── */
            case 7:
                generateReport(sys);
                printf("\n  Press ENTER to return to menu...");
                clearInputBuffer();
                break;

            /* ── [8] Booth control ── */
            case 8:
                boothControlMenu(sys);
                break;

            /* ── [9] Reset system ── */
            case 9:
                printf("  Are you sure you want to RESET the system? (y/n): ");
                if (fgets(confirm, sizeof(confirm), stdin) != NULL
                    && (confirm[0] == 'y' || confirm[0] == 'Y')) {
                    closeLogs();
                    initSystem(sys, sys->numBooths);
                    initLogs();
                    printf("  [RESET] System has been reset. All queues cleared.\n\n");
                } else {
                    printf("  Reset cancelled.\n");
                }
                printf("  Press ENTER to continue...");
                clearInputBuffer();
                break;

            /* ── [0] Exit ── */
            case 0:
                printf("\n  Generating final report before exit...\n");
                generateReport(sys);
                closeLogs();
                printBanner("THANK YOU — ELECTION SESSION CLOSED");
                printf("  Goodbye!\n\n");
                exit(0);
                break;

            default:
                printf("  [ERROR] Invalid choice. Please enter 0-9.\n");
                break;
        }
    }
}

/* ──────────────────────────────────────────────────────────
   manualVoterEntry()
   Allows the user to type in a voter's details manually.
   
   Steps:
     1. Prompt for Voter ID (alphanumeric, max MAX_ID_LEN-1 chars).
     2. Prompt for Voter Name.
     3. Ask voter type: Normal(1) or Priority(2).
     4. Build a Voter struct and call assignVoter().
   
   Input validation:
     - ID must not be empty.
     - Name must not be empty.
     - Type must be 1 or 2.
   ────────────────────────────────────────────────────────── */
void manualVoterEntry(ElectionSystem *sys) {
    Voter v;
    int   typeChoice;
    int   result;

    printBanner("ADD VOTER MANUALLY");

    /* ── Get Voter ID ── */
    do {
        printf("  Enter Voter ID (e.g., VT123456, max %d chars): ",
               MAX_ID_LEN - 1);
        fgets(v.voterID, MAX_ID_LEN, stdin);
        /* Strip trailing newline */
        v.voterID[strcspn(v.voterID, "\n")] = '\0';

        if (v.voterID[0] == '\0') {
            printf("  [ERROR] Voter ID cannot be empty.\n");
        }
    } while (v.voterID[0] == '\0');

    /* ── Get Voter Name ── */
    do {
        printf("  Enter Voter Name (max %d chars): ", MAX_NAME_LEN - 1);
        fgets(v.name, MAX_NAME_LEN, stdin);
        v.name[strcspn(v.name, "\n")] = '\0';

        if (v.name[0] == '\0') {
            printf("  [ERROR] Name cannot be empty.\n");
        }
    } while (v.name[0] == '\0');

    /* ── Get Voter Type ── */
    printf("  Voter Type:\n");
    printf("    [1] Normal Voter\n");
    printf("    [2] Priority Voter (Senior / Disabled / Pregnant)\n");
    printf("  Enter choice [1/2]: ");

    if (scanf("%d", &typeChoice) != 1 || (typeChoice != 1 && typeChoice != 2)) {
        printf("  Invalid input. Defaulting to Normal voter.\n");
        typeChoice = 1;
    }
    clearInputBuffer();

    v.priority      = (typeChoice == 2) ? VOTER_PRIORITY : VOTER_NORMAL;
    v.arrivalTime   = time(NULL);
    v.assignedBooth = -1;
    v.waitTime      = 0.0;
    v.processed     = 0;

    /* ── Assign to system ── */
    printf("\n");
    result = assignVoter(sys, v);

    switch (result) {
        case  1: printf("  [SUCCESS] Voter assigned to a booth.\n");    break;
        case  2: printf("  [INFO] Voter added to central waitlist.\n");  break;
        case  0: printf("  [REJECTED] Duplicate voter ID detected.\n"); break;
        case -1: printf("  [ERROR] System is full. Try again later.\n"); break;
    }

    printf("\n  Press ENTER to return to menu...");
    clearInputBuffer();
}

/* ──────────────────────────────────────────────────────────
   boothControlMenu()
   Allows the user to open or close individual booths.
   Shows current booth status before asking for input.
   ────────────────────────────────────────────────────────── */
void boothControlMenu(ElectionSystem *sys) {
    int boothNum;
    int action;   /* 1 = open, 2 = close */

    printBanner("BOOTH CONTROL");
    displayAllBooths(sys);

    printf("  Enter Booth Number to toggle (1-%d): ", sys->numBooths);
    if (scanf("%d", &boothNum) != 1 ||
        boothNum < 1 || boothNum > sys->numBooths) {
        printf("  [ERROR] Invalid booth number.\n");
        clearInputBuffer();
        return;
    }
    clearInputBuffer();

    printf("  [1] Open Booth %d\n", boothNum);
    printf("  [2] Close Booth %d\n", boothNum);
    printf("  Action: ");

    if (scanf("%d", &action) != 1 || (action != 1 && action != 2)) {
        printf("  [ERROR] Invalid action.\n");
        clearInputBuffer();
        return;
    }
    clearInputBuffer();

    if (action == 1) {
        openBooth(sys, boothNum - 1);
    } else {
        closeBooth(sys, boothNum - 1);
    }

    printf("\n  Press ENTER to return to menu...");
    clearInputBuffer();
}
