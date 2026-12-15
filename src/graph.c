#include "graph.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

graph* Gnew(int len)
{
    graph* g;

    g = malloc(sizeof(graph));
    if (!g) return NULL;

    if (!Ginit(g, len))
    {
        free(g);
        return NULL;
    }

    return g;
};

bool Ginit(graph* g, int len)
{
    g->vertices = malloc(len * len * sizeof(int*));
    if (!g) return false;

    g->len = len;
    return true;
}

void Gfree(graph* g)
{
    free(g->vertices);
    free(g);
};

int* Gat(graph* g, int u, int v) { return &(g->vertices[u * g->len + v]); };

void Gprint(graph* g)
{
    printf("graph (%d):\n", g->len);
    for (int i = 0; i < g->len; i++)
    {
        for (int j = 0; j < g->len; j++) { printf("%d ", *Gat(g, i, j)); }
        printf("\n");
    }
}
