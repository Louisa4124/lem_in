#include "queue.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * NOTE: making the queue general purpose
 *
 * This queue only stores int. Two ways to store any type:
 *
 * 1. By pointer (like libft's t_list): items is a `void**`, Qpush takes a
 *    `void*` and Qpop returns it (NULL if empty).
 *    - the queue API barely changes
 *    - the queue does not own the elements: the caller must allocate each
 *      one (one malloc per push for a struct) and free it after the pop,
 *      plus free what is left in the queue on an early exit
 *    - slow for a bfs: thousands of small allocations, scattered in memory
 *
 * 2. By value: the queue copies the element into its own buffer.
 *    Qinit(q, sizeof(elem)) stores an `elem_size`, items is a `char*` of
 *    cap * elem_size bytes, slot i is at items + i * elem_size.
 *      bool Qpush(queue* q, const void* elem);  // memcpy in
 *      bool Qpop(queue* q, void* out);          // memcpy out, false if empty
 *    - no allocation per element, nothing for the caller to free
 *    - Qpop/Qpeek cannot return -1 for "empty" anymore: they return a bool
 *      and write the element through `out`
 *    - no type checking: pushing the wrong type compiles fine
 *
 * For the bfs states (two ints), by value is the right choice.
 */

/*
 * Initialize a queue. Must be called before any operation.
 * If QUEUE_REALLOC is defined, allocate QUEUE_CAP items.
 *
 * @return false is memory allocation failed
 */
bool Qinit(queue* q)
{
    q->front = 0;
    q->size  = 0;
    q->cap   = QUEUE_CAP;
#ifdef QUEUE_REALLOC
    q->items = malloc(sizeof(int) * QUEUE_CAP);
    if (!q->items) return false;
#endif
    return true;
}

/*
 * Free the memory used by a queue.
 * If QUEUE_REALLOC is NOT defined, do nothing.
 */
void Qfree(queue* q)
{
#ifdef QUEUE_REALLOC
    free(q->items);
    q->items = NULL;
#else
    (void) q;
#endif
}

/*
 * Return true is queue is empty.
 */
bool Qempty(queue* q) { return (q->size == 0); };

/*
 * Return true is queue is full.
 */
bool Qfull(queue* q) { return (q->size == q->cap); };

/*
 * @return number of element in queue.
 */
int Qsize(queue* q) { return q->size; }

/*
 * Enqueue a value: add it to the queue's front.
 * If QUEUE_REALLOC is defined, pushing a value into a full
 * queue will resize the queue to growth.
 *
 * @return false if the memory allocation failed (QUEUE_REALLOC)
 * @return false if the queue is full
 */
bool Qpush(queue* q, int v)
{
    int rear;

    if (Qfull(q))
    {
#ifdef QUEUE_REALLOC
        int* p;
        int  cap;

        // realloc memory
        cap = q->cap * 2;
        p   = realloc(q->items, cap * sizeof(int));
        if (!p) return false;

        // shift data
        int rest = q->cap - q->front;
        memmove(p + (cap - rest), p + q->front, rest * sizeof(int));
        // ft_bzero(p + q->front, rest * sizeof(int));

        q->items = p;
        q->cap   = cap;
        q->front = cap - rest;
#else
        return false;
#endif
    }

    rear           = (q->front + q->size) % q->cap;
    q->items[rear] = v;
    q->size++;

    return true;
};

/*
 * Dequeue a value: pop a value from the rear.
 * If the queue is empty, return -1.
 *
 * @return value or -1
 */
int Qpop(queue* q)
{
    int value;

    if (Qempty(q)) { return -1; }

    value    = q->items[q->front];
    q->front = (q->front + 1) % q->cap;
    q->size--;
    return value;
};

/*
 * Return the rear value, but do not remove it from the queue.
 * If the queue is empty, return -1.
 *
 * @return value or -1
 */
int Qpeek(queue* q)
{
    if (Qempty(q)) { return -1; }

    return q->items[q->front];
};

/*
 * Print the queue.
 */
void Qprint(queue* q)
{
    int i;

    printf("queue: ");

    i = 0;
    while (i < q->size)
    {
        int j;

        j = (q->front + i) % q->cap;
        printf("%d ", q->items[j]);
        i++;
    }

    printf("\n");
};

/*
 * Print the queue, showing the memory layout.
 */
void Qmem(queue* q)
{
    int i;
    int rear;

    rear = (q->front + q->size) % q->cap;

    printf("queue %d(%d/%d):\t", q->front, q->size, q->cap);

    i = 0;
    while (i < q->cap)
    {
        if (i >= rear && i < q->front) printf("* ");
        else if (i == q->front) printf("[%d] ", q->items[i]);
        else printf("%d ", q->items[i]);
        i++;
    }
    printf("\n");
};

void test_queue(void)
{
    queue* q = malloc(sizeof(queue));

    Qinit(q);

    printf("pop: %d\n", Qpop(q));

    Qmem(q);
    Qpush(q, 1);
    Qpush(q, 2);
    Qpush(q, 3);
    Qpush(q, 4);
    Qpush(q, 5);

    Qmem(q);

    printf("pop: %d\n", Qpop(q));
    printf("pop: %d\n", Qpop(q));
    Qmem(q);

    Qpush(q, 6);
    Qpush(q, 7);
    Qmem(q);

    Qpush(q, 8);
    Qmem(q);
    Qpush(q, 1);
    Qpush(q, 1);
    Qpush(q, 1);
    Qpop(q);
    Qmem(q);
    Qpush(q, 1);
    Qmem(q);
    Qpush(q, 1);
    Qmem(q);
    Qpush(q, 9);
    Qmem(q);

    Qfree(q);
    free(q);
}
