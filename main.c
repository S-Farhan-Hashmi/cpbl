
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
#include "priorityheap.h"

/* Forward declarations of functions defined later in this file */
void welcomeScreen(void);
void mainMenu(ElectionSystem *sys);
void manualVoterEntry(ElectionSystem *sys);
void boothControlMenu(ElectionSystem *sys);
int  getBoothCount(void);
void printMenuHeader(void);
void viewPriorityHeapMenu(const ElectionSystem *sys);

/* Forward declarations for simulation functions (defined in simulation.c) */
void runSimulation(ElectionSystem *sys, int count);
void runInteractiveSimulation(ElectionSystem *sys);

int main(void)
{
    ElectionSystem sys;
    int numBooths;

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

void welcomeScreen(void) {
    printf("\n\n");
    printSeparator('*', 60);
    printf("*%58s*\n", "");
    printf("*%12s%-46s*\n", "", "AUTO ELECTION BOOTH QUEUE MANAGER");
    printf("*%58s*\n", "");
    printSeparator('*', 60);
    printf("\n");
}

int getBoothCount(void)
{
    int n;

    do
    {
        printf("  Enter number of voting booths to set up [1-%d]: ", MAX_BOOTHS);
        if (scanf("%d", &n) != 1)
        {
            n = 0; /* Force re-prompt on bad input */
        }
        clearInputBuffer();

        if (n < 1 || n > MAX_BOOTHS)
        {
            printf("  [ERROR] Please enter a value between 1 and %d.\n", MAX_BOOTHS);
        }
    } while (n < 1 || n > MAX_BOOTHS);

    return n;
}

void printMenuHeader(void)
{
    printf("\n");
    printSeparator('=', 60);
    printf("  MAIN MENU - AUTO ELECTION BOOTH QUEUE MANAGER\n");
    printSeparator('=', 60);
}

/* ─────────────────────────────────────────────────────────────
 *  Priority Heap Viewer
 * ───────────────────────────────────────────────────────────── */
void viewPriorityHeapMenu(const ElectionSystem *sys)
{
    printBanner("PRIORITY VOTER HEAP");

    printf("  This min-heap holds PRIORITY voters (seniors / disabled / pregnant).\n");
    printf("  They are ordered by arrival time — earliest-arrived is dispatched first.\n");
    printf("  Heap size: %d voter(s)\n", heapSize(&sys->priorityHeap));
    printSeparator('-', 60);

    heapDisplay(&sys->priorityHeap);

    printf("\n  [INFO] Priority voters are dispatched BEFORE any normal queue voter\n");
    printf("         when a booth becomes free on the next tick.\n");
}

/* ─────────────────────────────────────────────────────────────
 *  Main menu loop
 * ───────────────────────────────────────────────────────────── */
void mainMenu(ElectionSystem *sys)
{
    int  choice;
    int  simCount;
    char confirm[4];

    while (1)
    {
        printMenuHeader();

        /* Quick status line */
        printf("  Booths: %d | Arrived: %d | Processed: %d | Waitlist: %d"
               " | Heap: %d | Dupes: %d\n",
               sys->numBooths,
               sys->analytics.totalVotersArrived,
               sys->analytics.totalVotersProcessed,
               queueSize(&sys->waitlist),
               heapSize(&sys->priorityHeap),
               sys->analytics.duplicatesDetected);
        printSeparator('-', 60);

        /* ── Menu options ── */
        printf("  [1]  Add Voter Manually\n");
        printf("  [2]  Batch Simulation (add random voters)\n");
        printf("  [3]  Interactive Election Day Simulation\n");
        printf("  [4]  Process One Voting Tick (all booths)\n");
        printf("  [5]  View All Queue Contents\n");
        printf("  [6]  Analytics Dashboard\n");
        printf("  [7]  Generate Report File\n");
        printf("  [8]  Open / Close a Booth\n");
        printf("  [9]  Reset System\n");
        printf("  [10] View Priority Heap\n");
        printf("  [11] Save Session\n");
        printf("  [12] Load Session\n");
        printf("  [13] Replay Session\n");
        printf("  [0]  Exit\n");
        printSeparator('-', 60);

        printf("  Enter your choice: ");
        if (scanf("%d", &choice) != 1)
        {
            choice = -1; /* Invalid input sentinel */
        }
        clearInputBuffer();

        switch (choice)
        {

        /* ── [1] Manual voter entry ── */
        case 1:
            manualVoterEntry(sys);
            break;

        /* ── [2] Batch simulation ── */
        case 2:
            printf("  Enter number of random voters to simulate [1-50]: ");
            if (scanf("%d", &simCount) != 1 || simCount < 1 || simCount > 50)
            {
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
            if (fgets(confirm, sizeof(confirm), stdin) != NULL &&
                (confirm[0] == 'y' || confirm[0] == 'Y'))
            {
                closeLogs();
                initSystem(sys, sys->numBooths);
                initLogs();
                printf("  [RESET] System has been reset. All queues cleared.\n\n");
            }
            else
            {
                printf("  Reset cancelled.\n");
            }
            printf("  Press ENTER to continue...");
            clearInputBuffer();
            break;

        /* ── [10] View Priority Heap ── */
        case 10:
            viewPriorityHeapMenu(sys);
            printf("\n  Press ENTER to return to menu...");
            clearInputBuffer();
            break;

        /* ── [11] Save Session ── */
        case 11:
            if (saveSession(sys)) {
                printf("  [SAVE] Session state saved successfully.\n");
                printf("  File: %s\n", SAVE_PATH);
            } else {
                printf("  [ERROR] Save failed. Ensure the 'logs/' directory exists.\n");
            }
            printf("\n  Press ENTER to return to menu...");
            clearInputBuffer();
            break;

        /* ── [12] Load Session ── */
        case 12:
            printf("  This will REPLACE the current session with the saved state.\n");
            printf("  Are you sure? (y/n): ");
            if (fgets(confirm, sizeof(confirm), stdin) != NULL &&
                (confirm[0] == 'y' || confirm[0] == 'Y'))
            {
                if (!loadSession(sys)) {
                    printf("  [ERROR] Load failed. Check that a save file exists.\n");
                }
            }
            else
            {
                printf("  Load cancelled.\n");
            }
            printf("\n  Press ENTER to return to menu...");
            clearInputBuffer();
            break;

        /* ── [13] Replay Session ── */
        case 13:
            replaySession();
            printf("\n  Press ENTER to return to menu...");
            clearInputBuffer();
            break;

        /* ── [0] Exit ── */
        case 0:
            printf("\n  Generating final report before exit...\n");
            generateReport(sys);
            closeLogs();
            printBanner("THANK YOU - ELECTION SESSION CLOSED");
            printf("  Goodbye!\n\n");
            exit(0);
            break;

        default:
            printf("  [ERROR] Invalid choice. Please enter 0-13.\n");
            break;
        }
    }
}

/* ─────────────────────────────────────────────────────────────
 *  Manual voter entry
 * ───────────────────────────────────────────────────────────── */
void manualVoterEntry(ElectionSystem *sys)
{
    Voter v;
    int   typeChoice;
    int   result;

    printBanner("ADD VOTER MANUALLY");

    /* ── Get Voter ID ── */
    do
    {
        printf("  Enter Voter ID (e.g., VT123456, max %d chars): ",
               MAX_ID_LEN - 1);
        fgets(v.voterID, MAX_ID_LEN, stdin);
        /* Strip trailing newline */
        v.voterID[strcspn(v.voterID, "\n")] = '\0';

        if (v.voterID[0] == '\0')
        {
            printf("  [ERROR] Voter ID cannot be empty.\n");
        }
    } while (v.voterID[0] == '\0');

    /* ── Get Voter Name ── */
    do
    {
        printf("  Enter Voter Name (max %d chars): ", MAX_NAME_LEN - 1);
        fgets(v.name, MAX_NAME_LEN, stdin);
        v.name[strcspn(v.name, "\n")] = '\0';

        if (v.name[0] == '\0')
        {
            printf("  [ERROR] Name cannot be empty.\n");
        }
    } while (v.name[0] == '\0');

    /* ── Get Voter Type ── */
    printf("  Voter Type:\n");
    printf("    [1] Normal Voter\n");
    printf("    [2] Priority Voter (Senior / Disabled / Pregnant)\n");
    printf("  Enter choice [1/2]: ");

    if (scanf("%d", &typeChoice) != 1 || (typeChoice != 1 && typeChoice != 2))
    {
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

    switch (result)
    {
    case 1:
        if (v.priority == VOTER_PRIORITY)
            printf("  [SUCCESS] Priority voter added to min-heap.\n");
        else
            printf("  [SUCCESS] Voter assigned to a booth queue.\n");
        break;
    case 2:
        printf("  [INFO] Voter added to central waitlist.\n");
        break;
    case 0:
        printf("  [REJECTED] Duplicate voter ID detected.\n");
        break;
    case -1:
        printf("  [ERROR] System is full. Try again later.\n");
        break;
    }

    printf("\n  Press ENTER to return to menu...");
    clearInputBuffer();
}

/* ─────────────────────────────────────────────────────────────
 *  Booth control menu
 * ───────────────────────────────────────────────────────────── */
void boothControlMenu(ElectionSystem *sys)
{
    int boothNum;
    int action; /* 1 = open, 2 = close */

    printBanner("BOOTH CONTROL");
    displayAllBooths(sys);

    printf("  Enter Booth Number to toggle (1-%d): ", sys->numBooths);
    if (scanf("%d", &boothNum) != 1 ||
        boothNum < 1 || boothNum > sys->numBooths)
    {
        printf("  [ERROR] Invalid booth number.\n");
        clearInputBuffer();
        return;
    }
    clearInputBuffer();

    printf("  [1] Open Booth %d\n", boothNum);
    printf("  [2] Close Booth %d\n", boothNum);
    printf("  Action: ");

    if (scanf("%d", &action) != 1 || (action != 1 && action != 2))
    {
        printf("  [ERROR] Invalid action.\n");
        clearInputBuffer();
        return;
    }
    clearInputBuffer();

    if (action == 1)
    {
        openBooth(sys, boothNum - 1);
    }
    else
    {
        closeBooth(sys, boothNum - 1);
    }

    printf("\n  Press ENTER to return to menu...");
    clearInputBuffer();
}
