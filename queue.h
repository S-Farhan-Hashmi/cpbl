

#ifndef QUEUE_H
#define QUEUE_H

#include "voter.h"

typedef struct {
    Voter data[MAX_QUEUE_SIZE];  /* Array holding the voters in queue order  */
    int   front;                 /* Index of the front element (to dequeue)  */
    int   rear;                  /* Index of the next available slot          */
    int   size;                  /* Current number of elements in queue       */
} Queue;

/* Initialise a queue — must be called before any other operation */
void initQueue(Queue *q);

/* Check if queue has no elements */
int isEmpty(const Queue *q);

/* Check if queue has reached MAX_QUEUE_SIZE */
int isFull(const Queue *q);

/* Return current number of voters in queue (0 if empty) */
int queueSize(const Queue *q);

int enqueue(Queue *q, Voter v);

int dequeue(Queue *q, Voter *out);

int peekFront(const Queue *q, Voter *out);

void displayQueue(const Queue *q, int boothID);

#endif 
