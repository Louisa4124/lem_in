#include "adjency.h"
#include "libft.h"
#include "path.h"
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

bool bfs(int* used, int src, int sink, path* parents, adjacency* adj);

void printArr(int n, int* arr);

void reverseArr(int n, int* arr)
{
    int left;
    int buf;

    left = 0;
    n--;
    while (left < n)
    {
        buf       = arr[left];
        arr[left] = arr[n];
        arr[n]    = buf;
        left++;
        n--;
    }
}

bool pathFinder(adjacency* adj, int V, int src, int sink, t_list** paths)
{
    int* cap = calloc(V, sizeof(int));
    for (int i = 0; i <= V; i++) { cap[i] = 1; }

    int r = 1;

    int kaboum = 20;
    while (r)
    {
        if (!kaboum--)
        {
            printf("kaboum!\n");
            return false;
        }

        path* parents = Pnew(V + 1);
        // printArr(V, cap);
        r = bfs(cap, src, sink, parents, adj);
        if (!r) { break; }

        // printArr(parents->len * 2, parents->nodes);
        reverseArr(parents->len, parents->nodes);
        // printArr(parents->len * 2, parents->nodes);

        t_list* n = ft_lstnew(parents);

        if (*paths == NULL || ((path*) (*paths)->content)->len > parents->len)
            ft_lstadd_front(paths, n);
        else ft_lstadd_back(paths, n);

        for (int i = 1; i < parents->len - 1; i++)
        {
            int v  = parents->nodes[i];
            cap[v] = 0;
        }
    }

    free(cap);
    if (*paths == NULL) return false;
    return true;
}

extern int g_ants;
extern int g_ends;

// move all ants starting from end
void advance(path* p)
{
    int ant;

    for (int i = p->len - 1; i > 0; i--)
    {
        ant = p->nodes[i + p->len];
        if (ant)
        {
            // print ant movement
            printf("L%d-%d ", ant, p->nodes[i + 1]);
            // mark room as empty
            p->nodes[i + p->len] = 0;

            // if next room is not sink, mark it occupied by ant
            if (i != p->len - 2) { p->nodes[i + 1 + p->len] = ant; }
            // else, increase ends counter
            else g_ends++;
        }
    }
}

void dispatchAnts(path* p)
{
    static int ant_id = 1;

    // no more ants to dispath
    if (ant_id > g_ants) return;

    // compute if wait for another path or not
    // if (p->len - 2)

    // print ant movement
    printf("L%d-%d ", ant_id, p->nodes[1]);
    // mark first room as occupied by ant
    p->nodes[p->len + 1] = ant_id;
    ant_id++;
}

void pathRunner(t_list* paths, int ants)
{
    printf("\nants: %d\n\n", ants);
    ft_lstiter(paths, VVCAST dispatchAnts);
    printf("\n");

    while (g_ends < g_ants)
    {
        ft_lstiter(paths, VVCAST advance);
        ft_lstiter(paths, VVCAST dispatchAnts);
        printf("\n");
    }

    printf("\n");
}

// list of list
//
//
// residual capac grpah
// graph*     g   = Gnew(V + 1);

// for (int i = 0; i < V + 1; i++)
// {
// int u = edges[i][0];
// int v = edges[i][1];
// printf("(%d-%d) ", u, v);
// *Gat(g, u, v) = 1;
// }
// printf("\n");
// Gprint(g);
