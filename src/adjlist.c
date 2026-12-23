#include "adjlist.h"

#include <stdio.h>
#include <stdlib.h>

adjlist* ALnew(int n)
{
    adjlist* a;

    a = malloc(sizeof(adjlist));
    if (!a) return NULL;

    a->nodes = calloc(n * n, sizeof(int));
    if (!a->nodes)
    {
        free(a);
        return NULL;
    }
    a->n = n;

    return a;
}

void ALfree(adjlist* p)
{
    free(p->nodes);
    free(p);
}

void ALprint(adjlist* a)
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

// true if `adjacent` is already in the row of node_id
static bool ALhas(adjlist* a, int node_id, int adjacent)
{
    int i = 1;
    int v;

    while ((v = ALnext(a, node_id, &i)) != -1)
        if (v == adjacent) return true;
    return false;
}

bool ALadd(adjlist* a, int node_id, int adjacent)
{
    int p;

    if (node_id >= a->n) return false;
    if (ALhas(a, node_id, adjacent)) return false;

    p = a->nodes[node_id * a->n];

    p++;

    a->nodes[node_id * a->n + p] = adjacent;
    a->nodes[node_id * a->n]     = p;

    return true;
}

int ALcount(adjlist* a, int nid)
{
    if (nid >= a->n) return -1;
    return a->nodes[nid * a->n];
}

int ALnext(adjlist* a, int nid, int* counter)
{
    // node does not exist
    if (nid >= a->n) return -1;

    // node has no more adjacent node
    if (*counter > a->nodes[nid * a->n]) return -1;

    return a->nodes[nid * a->n + (*counter)++];
}
