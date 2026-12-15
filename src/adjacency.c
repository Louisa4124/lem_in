#include "adjency.h"
#include <stdio.h>
#include <stdlib.h>

adjacency* Anew(int n)
{
    adjacency* a;

    a = malloc(sizeof(adjacency));
    if (!a) return NULL;

    n++;

    a->nodes = malloc(n * n * sizeof(int));
    if (!a->nodes)
    {
        free(a);
        return NULL;
    }
    a->n = n;

    return a;
}

void Afree(adjacency* p)
{
    free(p->nodes);
    free(p);
}

void Aprint(adjacency* a)
{
    int i;

    printf("adj: \n");
    i = 0;
    while (i < a->n)
    {
        printf("%d: ", i);
        int j = 1;
        while (j <= a->nodes[i * a->n])
        {
            printf("[%d] ", a->nodes[i * a->n + j]);
            j++;
        }
        i++;
        printf("\n");
    }
}

bool AaddAdjToNode(adjacency* a, int node_id, int adjacent)
{
    int p;

    if (node_id >= a->n) return false;
    // TODO: remove duplicate
    // if (isIn()) return false;

    p = a->nodes[node_id * a->n];

    p++;

    a->nodes[node_id * a->n + p] = adjacent;
    a->nodes[node_id * a->n]     = p;

    return true;
}

int AgetNodeAdjCount(adjacency* a, int nid)
{
    if (nid >= a->n) return -1;
    return a->nodes[nid * a->n];
}

int AgetNextAdj(adjacency* a, int nid, int* counter)
{
    // node does not exist
    if (nid >= a->n) return -1;

    // node has no more adjacent node
    if (*counter > a->nodes[nid * a->n]) return -1;

    return a->nodes[nid * a->n + (*counter)++];
}
