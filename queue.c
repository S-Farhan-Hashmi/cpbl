

#include <stdio.h>
#include <string.h>
#include "queue.h"
#include "voter.h"

void initQueue(Queue *q) {
    q->front = 0;
    q->rear  = 0;
    q->size  = 0;
    /* Zero out the data array for safety */
    memset(q->data, 0, sizeof(q->data));
}

int isEmpty(const Queue *q) {
    return (q->size == 0);
}

int isFull(const Queue *q) {
    return (q->size == MAX_QUEUE_SIZE);
}

int queueSize(const Queue *q) {
    return q->size;
}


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

         
        insertAt = q->front; /* default: front of queue */

        for (i = q->rear - 1; i >= q->front; i--) {
            if (q->data[i].priority == VOTER_PRIORITY) {
                insertAt = i + 1; /* one slot after the last priority voter */
                break;
            }
        }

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

int peekFront(const Queue *q, Voter *out) {
    if (isEmpty(q)) {
        return FALSE;
    }
    *out = q->data[q->front];
    return TRUE;
}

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
