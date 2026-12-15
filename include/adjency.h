#ifndef ADJACENCY_H
#define ADJACENCY_H

#include <stdbool.h>
typedef struct {
  int n; // number of nodes
  int *nodes;
} adjacency;

adjacency *Anew(int n);
void Afree(adjacency *p);

void Aprint(adjacency *p);
bool AaddAdjToNode(adjacency *a, int node_id, int adjacent);
int AgetNodeAdjCount(adjacency *a, int nid);
int AgetNextAdj(adjacency *a, int nid, int *counter);

#endif
