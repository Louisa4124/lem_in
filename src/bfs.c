#include "adjency.h"
#include "path.h"
#include "queue.h"
#include <stdio.h>
#include <stdlib.h>

void printArr(int n, int* arr)
{
    for (int i = 0; i < n; i++) { printf("%d ", arr[i]); }
    printf("\n");
}

// cap: array of used vertices
// path: path found
// src: source
// sink: target
// adj: grpah

int bfs(int* cap, int src, int sink, path* parents, adjacency* adj)
{
    int V = sink + 1;

    queue q;
    Qinit(&q);
    Qpush(&q, src);

    int* p    = calloc(V, sizeof(int));   // parents
    int* used = calloc(V, sizeof(int));   // used for this iteration

    used[src] = 1;
    p[src]    = -1;

    while (!Qempty(&q))
    {
        int v = Qpop(&q);

        int i = 1;
        int u;
        while ((u = AgetNextAdj(adj, v, &i)) != -1)
        {
            // printf("checking edge from %d to %d (cap%d %d):", v, u, u, cap[u]);
            if (!used[u] && cap[u])
            {
                // printf("not used\n");
                used[u] = 1;
                Qpush(&q, u);
                p[u] = v;

                if (u == sink)
                {
                    // printf("sinked ");
                    int j = 0;
                    for (int v = u; v != -1; v = p[v])
                    {
                        parents->nodes[j] = v;
                        j++;
                    }
                    parents->len = j;

                    Qfree(&q);
                    free(used);
                    free(p);
                    return 1;
                }
            }
            else
            {
                // printf("used \n");
            }
        }
    }

    Qfree(&q);
    free(used);
    free(p);
    return 0;
}
