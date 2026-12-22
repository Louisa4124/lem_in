#ifndef ADJLIST_H
#define ADJLIST_H

#include <stdbool.h>
typedef struct {
  int n; // number of nodes
  int *nodes;
} adjlist;

adjlist *ALnew(int n);
void ALfree(adjlist *p);

void ALprint(adjlist *p);
bool ALadd(adjlist *a, int node_id, int adjacent);
int ALcount(adjlist *a, int nid);
int ALnext(adjlist *a, int nid, int *counter);

#endif
