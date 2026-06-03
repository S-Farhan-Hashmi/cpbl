/*
 * ============================================================
 *  queue.c  —  Array-Based Queue Implementation
 *  AUTO ELECTION BOOTH QUEUE MANAGER
 * ============================================================
 *
 *  DSA CONCEPTS DEMONSTRATED:
 *   ┌─────────────────────────────────────────────────────┐
 *   │  LINEAR QUEUE  — front/rear pointer arithmetic       │
 *   │  PRIORITY INSERTION — right-shift to insert in O(n) │
 *   └─────────────────────────────────────────────────────┘
 *
 *  HOW THE QUEUE WORKS (visual):
 *
 *    After enqueue(Normal), enqueue(Normal), enqueue(Priority):
 *
 *    index:   0         1         2
 *           [Normal1] [Normal2] [Priority]   ← wrong! priority must be first
 *
 *    With priority insertion logic:
 *    index:   0          1         2
 *           [Priority] [Normal1] [Normal2]   ← correct! priority at front
 *
 *    After adding a second Priority:
 *    index:   0           1           2         3
 *           [Priority1] [Priority2] [Normal1] [Normal2]  ← new priority behind last priority
 *
 *  This keeps the queue FAIR within each group and avoids a
 *  separate data structure (single array = simpler code).
 * ============================================================
 */

#include <stdio.h>
#include <string.h>
#include "queue.h"
#include "voter.h"

/* ──────────────────────────────────────────────────────────
   initQueue()
   Sets front, rear, and size to 0.
   Must be called before any queue is used.
   ────────────────────────────────────────────────────────── */
void initQueue(Queue *q) {
    q->front = 0;
    q->rear  = 0;
    q->size  = 0;
    /* Zero out the data array for safety */
    memset(q->data, 0, sizeof(q->data));
}

/* ──────────────────────────────────────────────────────────
   isEmpty()
   Returns TRUE(1) when size == 0.
   ────────────────────────────────────────────────────────── */
int isEmpty(const Queue *q) {
    return (q->size == 0);
}

/* ──────────────────────────────────────────────────────────
   isFull()
   Returns TRUE(1) when size == MAX_QUEUE_SIZE.
   ────────────────────────────────────────────────────────── */
int isFull(const Queue *q) {
    return (q->size == MAX_QUEUE_SIZE);
}

/* ──────────────────────────────────────────────────────────
   queueSize()
   Returns the number of voters currently in the queue.
   ────────────────────────────────────────────────────────── */
int queueSize(const Queue *q) {
    return q->size;
}

/* ──────────────────────────────────────────────────────────
   enqueue()
   Adds voter v to the queue using the following strategy:
   
   Case 1 — NORMAL voter:
     Simply place at data[rear] and increment rear.
     Time: O(1).
   
   Case 2 — PRIORITY voter:
     Step A: Find the insertion point.
             Scan from rear-1 toward front.
             Find the last index that holds a PRIORITY voter.
             insertAt = (lastPriorityIndex + 1).
             If no priority voter found, insertAt = front.
     
     Step B: Shift all voters from insertAt to rear-1 one
             position to the RIGHT to make room.
     
     Step C: Place the new priority voter at data[insertAt].
     
     Time: O(n) — must shift up to n elements.
   ────────────────────────────────────────────────────────── */
int enqueue(Queue *q, Voter v) {
    int insertAt;  /* Index where new voter will be placed    */
    int i;         /* Loop counter for shift operation         */

    /* Guard: refuse if queue is full */
    if (isFull(q)) {
        return FALSE;
    }

    if (v.priority == VOTER_NORMAL) {
        /* ── CASE 1: Normal voter — append at rear ── */
        q->data[q->rear] = v;
        q->rear++;
        q->size++;

    } else {
        /* ── CASE 2: Priority voter — find insertion point ── */

        /*
         * Start from the last occupied slot (rear - 1) and scan
         * backward. We want to find the last existing priority voter
         * so that the new priority voter goes BEHIND them (fair ordering).
         *
         * insertAt = index AFTER the last priority voter.
         * If no priority voter is in the queue, insertAt = front
         * (the priority voter goes to the very front).
         */
        insertAt = q->front; /* default: front of queue */

        for (i = q->rear - 1; i >= q->front; i--) {
            if (q->data[i].priority == VOTER_PRIORITY) {
                insertAt = i + 1; /* one slot after the last priority voter */
                break;
            }
        }

        /*
         * Shift all voters from insertAt to rear-1 one slot right.
         *
         * Example before shift (rear=3, insertAt=1):
         *   [0: P1] [1: N1] [2: N2]   rear=3
         *
         * After shift:
         *   [0: P1] [1: N1] [2: N1] [3: N2]   (N1 duplicated temporarily)
         *
         * After writing new voter at insertAt=1:
         *   [0: P1] [1: P2(new)] [2: N1] [3: N2]  ← correct!
         */
        for (i = q->rear; i > insertAt; i--) {
            q->data[i] = q->data[i - 1];
        }

        /* Place the priority voter at the computed insertion point */
        q->data[insertAt] = v;
        q->rear++;
        q->size++;
    }

    return TRUE;
}

/* ──────────────────────────────────────────────────────────
   dequeue()
   Removes the voter at the FRONT of the queue.
   
   Shift strategy:
     After removing data[front], all remaining elements shift
     left by 1 so front stays at index 0.
     (This avoids wrap-around complexity for beginners.)
   
   Time: O(n) for the shift, but keeps queue always compact
         starting at index 0 — simpler to debug and display.
   ────────────────────────────────────────────────────────── */
int dequeue(Queue *q, Voter *out) {
    int i; /* Loop counter for left-shift operation */

    /* Guard: nothing to remove */
    if (isEmpty(q)) {
        return FALSE;
    }

    /* Save the front voter into the output pointer */
    *out = q->data[q->front];

    /*
     * Shift every remaining voter one position to the LEFT.
     * This keeps the data array compact (front always = 0).
     */
    for (i = q->front; i < q->rear - 1; i++) {
        q->data[i] = q->data[i + 1];
    }

    q->rear--;  /* Rear moves one step left */
    q->size--;  /* One fewer element         */

    return TRUE;
}

/* ──────────────────────────────────────────────────────────
   peekFront()
   Returns (by pointer) the voter at the front WITHOUT
   removing them. Safe to call on an empty queue (returns 0).
   ────────────────────────────────────────────────────────── */
int peekFront(const Queue *q, Voter *out) {
    if (isEmpty(q)) {
        return FALSE;
    }
    *out = q->data[q->front];
    return TRUE;
}

/* ──────────────────────────────────────────────────────────
   displayQueue()
   Prints all voters in the queue from front to rear.
   Shows position number, ID, name, and priority label.
   ────────────────────────────────────────────────────────── */
void displayQueue(const Queue *q, int boothID) {
    int i;
    int pos;

    if (isEmpty(q)) {
        printf("  (Booth %d queue is empty)\n", boothID);
        return;
    }

    printf("  Booth %d Queue  [%d voter(s)]:\n", boothID, q->size);
    printf("  %-4s  %-12s  %-24s  %-8s\n",
           "Pos", "Voter ID", "Name", "Priority");
    printf("  %-4s  %-12s  %-24s  %-8s\n",
           "---", "--------", "----", "--------");

    pos = 1;
    for (i = q->front; i < q->rear; i++) {
        printf("  %-4d  %-12s  %-24s  %-8s\n",
               pos,
               q->data[i].voterID,
               q->data[i].name,
               (q->data[i].priority == VOTER_PRIORITY) ? "[PRIOR]" : "Normal");
        pos++;
    }
    printf("\n");
}
