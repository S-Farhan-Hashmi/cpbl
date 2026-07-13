
#ifndef PRIORITYHEAP_H
#define PRIORITYHEAP_H

#include "voter.h"

/*
 * priorityheap.h — Array-based binary min-heap for priority voter dispatch.
 *
 * Key property: the voter with the EARLIEST arrivalTime is always at the
 * root (index 0) and is returned first by heapExtractMin().
 *
 * This gives true priority-queue semantics: among all VOTER_PRIORITY voters
 * in the system, whoever arrived first is dispatched to a free booth first.
 */

#define MAX_HEAP_SIZE 200   /* Maximum priority voters in the heap at once */

typedef struct {
    Voter data[MAX_HEAP_SIZE];  /* Heap array (0-indexed)                  */
    int   size;                 /* Current number of elements in heap       */
} PriorityHeap;

/* ── Core operations ── */

/* Initialise the heap — call before any other operation */
void heapInit(PriorityHeap *h);

/*
 * Insert voter v into the heap.
 * Returns 1 on success, 0 if heap is full.
 */
int heapInsert(PriorityHeap *h, Voter v);

/*
 * Remove and return the voter with the smallest arrivalTime (min element).
 * Stores the removed voter in *out.
 * Returns 1 on success, 0 if heap is empty.
 */
int heapExtractMin(PriorityHeap *h, Voter *out);

/*
 * Inspect the min element without removing it.
 * Stores the peeked voter in *out.
 * Returns 1 on success, 0 if empty.
 */
int heapPeek(const PriorityHeap *h, Voter *out);

/* Return current number of voters in heap */
int heapSize(const PriorityHeap *h);

/* Return 1 if heap is empty, 0 otherwise */
int heapIsEmpty(const PriorityHeap *h);

/* Print all heap contents (for the menu display option) */
void heapDisplay(const PriorityHeap *h);

#endif /* PRIORITYHEAP_H */
