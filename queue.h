</*
 * ============================================================
 *  queue.h  —  Array-Based Queue Module (Header)
 *  AUTO ELECTION BOOTH QUEUE MANAGER
 * ============================================================
 *
 *  DSA Concept: LINEAR QUEUE using a fixed-size array.
 *
 *  Why array instead of linked list?
 *    - O(1) enqueue/dequeue in normal case.
 *    - Simple index arithmetic — easy to understand and debug.
 *    - Fits perfectly in the booth's local memory (no malloc).
 *
 *  Priority insertion is O(n) because we must shift elements,
 *  but keeps a SINGLE unified queue (no separate priority queue).
 * ============================================================
 */

#ifndef QUEUE_H
#define QUEUE_H

#include "voter.h"

/* ─────────────────────────────────────────────
   QUEUE STRUCT
   Stores voters in a fixed-size array.
   'front' = index of the first voter (next to dequeue).
   'rear'  = index AFTER the last voter (next empty slot).
   'size'  = current number of voters inside.
   ───────────────────────────────────────────── */
typedef struct {
    Voter data[MAX_QUEUE_SIZE];  /* Array holding the voters in queue order  */
    int   front;                 /* Index of the front element (to dequeue)  */
    int   rear;                  /* Index of the next available slot          */
    int   size;                  /* Current number of elements in queue       */
} Queue;

/* ─────────────────────────────────────────────
   FUNCTION DECLARATIONS
   (Implementations in queue.c)
   ───────────────────────────────────────────── */

/* Initialise a queue — must be called before any other operation */
void initQueue(Queue *q);

/* Check if queue has no elements */
int isEmpty(const Queue *q);

/* Check if queue has reached MAX_QUEUE_SIZE */
int isFull(const Queue *q);

/* Return current number of voters in queue (0 if empty) */
int queueSize(const Queue *q);

/*
 * enqueue()
 * Adds a voter to the queue.
 *
 * Priority Logic (KEY DSA CONCEPT):
 *   - VOTER_NORMAL   → appended at rear (O(1))
 *   - VOTER_PRIORITY → scans backward from rear,
 *                      shifts normal voters right by 1,
 *                      inserts priority voter behind the
 *                      LAST existing priority voter (O(n)).
 *
 * Returns: 1 on success, 0 if queue is full.
 */
int enqueue(Queue *q, Voter v);

/*
 * dequeue()
 * Removes and returns the voter at the FRONT of the queue.
 * Front pointer advances by 1.
 * Returns: 1 on success, 0 if queue is empty.
 * The removed voter is written to *out.
 */
int dequeue(Queue *q, Voter *out);

/*
 * peekFront()
 * Returns the voter at the front WITHOUT removing them.
 * Useful for displaying "next to vote".
 * Returns: 1 on success, 0 if empty.
 */
int peekFront(const Queue *q, Voter *out);

/*
 * displayQueue()
 * Prints all voters currently in the queue, front-to-back.
 * Shows position, ID, name, and priority status.
 */
void displayQueue(const Queue *q, int boothID);

#endif /* QUEUE_H */
