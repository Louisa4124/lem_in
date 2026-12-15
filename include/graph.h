#ifndef GRAPH_H
#define GRAPH_H
#include <stdbool.h>

typedef struct {
  int len;
  int *vertices;
} graph;

graph *Gnew(int len);
bool Ginit(graph *g, int len);
void Gfree(graph *);

int *Gat(graph *g, int u, int v);
void Gprint(graph *g);

#endif
