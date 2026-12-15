#ifndef QUEUE_H
# define QUEUE_H
# include <stdbool.h>

#define QUEUE_CAP 5
#define QUEUE_REALLOC

typedef struct {
  int   front;
  int   size;
  int   cap;
#ifdef QUEUE_REALLOC
  int*  items;
#else
  int   items[QUEUE_CAP];
#endif
} queue;

bool  Qinit(queue*);
void  Qfree(queue*);

bool  Qempty(queue*);
bool  Qfull(queue*);

int   Qpeek(queue*);

bool  Qpush(queue*, int);
int   Qpop(queue*);

void  Qprint(queue*);
void  Qmem(queue*);

#endif
