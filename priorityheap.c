
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "priorityheap.h"

/*
 * priorityheap.c — Binary min-heap implementation keyed on arrivalTime.
 *
 * Internal layout (0-indexed array):
 *   Parent of node i  : (i - 1) / 2
 *   Left child of i   : 2*i + 1
 *   Right child of i  : 2*i + 2
 *
 * Min-heap invariant: data[parent].arrivalTime <= data[child].arrivalTime
 * for every node in the tree.  This ensures extractMin() always yields the
 * voter who has been waiting the longest.
 */

/* ── Internal helpers ── */

/* Swap two Voter elements in the array */
static void heapSwap(Voter *a, Voter *b) {
    Voter tmp = *a;
    *a = *b;
    *b = tmp;
}

/*
 * siftUp — called after inserting at the last position.
 * Moves the new element up until the min-heap property is restored.
 */
static void siftUp(PriorityHeap *h, int idx) {
    int parent;
    while (idx > 0) {
        parent = (idx - 1) / 2;
        if (h->data[parent].arrivalTime > h->data[idx].arrivalTime) {
            heapSwap(&h->data[parent], &h->data[idx]);
            idx = parent;
        } else {
            break;  /* Heap property satisfied */
        }
    }
}

/*
 * siftDown — called after removing the root and placing the last element there.
 * Moves the element down until the min-heap property is restored.
 */
static void siftDown(PriorityHeap *h, int idx) {
    int smallest;
    int left, right;

    while (1) {
        smallest = idx;
        left     = 2 * idx + 1;
        right    = 2 * idx + 2;

        /* Check if left child is smaller than current smallest */
        if (left < h->size &&
            h->data[left].arrivalTime < h->data[smallest].arrivalTime) {
            smallest = left;
        }

        /* Check if right child is smaller than current smallest */
        if (right < h->size &&
            h->data[right].arrivalTime < h->data[smallest].arrivalTime) {
            smallest = right;
        }

        if (smallest != idx) {
            heapSwap(&h->data[smallest], &h->data[idx]);
            idx = smallest;
        } else {
            break;  /* Heap property satisfied */
        }
    }
}

/* ── Public API ── */

void heapInit(PriorityHeap *h) {
    h->size = 0;
    /* Zero out data array for cleanliness */
    memset(h->data, 0, sizeof(h->data));
}

int heapInsert(PriorityHeap *h, Voter v) {
    if (h->size >= MAX_HEAP_SIZE) {
        return 0;  /* Heap is full */
    }

    /* Place the new voter at the end of the array */
    h->data[h->size] = v;
    h->size++;

    /* Restore heap property by bubbling up */
    siftUp(h, h->size - 1);

    return 1;
}

int heapExtractMin(PriorityHeap *h, Voter *out) {
    if (h->size == 0) {
        return 0;  /* Heap is empty */
    }

    /* The minimum is always at the root (index 0) */
    *out = h->data[0];

    /* Move the last element to the root */
    h->size--;
    if (h->size > 0) {
        h->data[0] = h->data[h->size];
        /* Restore heap property by pushing root down */
        siftDown(h, 0);
    }

    return 1;
}

int heapPeek(const PriorityHeap *h, Voter *out) {
    if (h->size == 0) {
        return 0;
    }
    *out = h->data[0];
    return 1;
}

int heapSize(const PriorityHeap *h) {
    return h->size;
}

int heapIsEmpty(const PriorityHeap *h) {
    return (h->size == 0);
}

void heapDisplay(const PriorityHeap *h) {
    int i;
    struct tm *tm_info;
    char timebuf[24];

    if (h->size == 0) {
        printf("  (Priority heap is currently empty)\n");
        return;
    }

    printf("\n  %-5s  %-12s  %-26s  %-20s\n",
           "Rank", "Voter ID", "Name", "Arrival Time");
    printf("  %-5s  %-12s  %-26s  %-20s\n",
           "----", "--------", "----", "------------");

    for (i = 0; i < h->size; i++) {
        tm_info = localtime(&h->data[i].arrivalTime);
        strftime(timebuf, sizeof(timebuf), "%Y-%m-%d %H:%M:%S", tm_info);

        printf("  %-5d  %-12s  %-26s  %-20s\n",
               i + 1,
               h->data[i].voterID,
               h->data[i].name,
               timebuf);
    }
    printf("\n  Min (next dispatch): %s (%s)\n",
           h->data[0].name, h->data[0].voterID);
}
