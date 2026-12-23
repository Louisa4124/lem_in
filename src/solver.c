#include "adjlist.h"
#include "bfs.h"
#include "libft.h"
#include "path.h"
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

extern int g_debug;

// Apply the augmenting path stored in `parent` (see bfs) to prev/next.
// A step between two rooms a -> b is either:
//  - (a, out) -> (b, in): new flow on tunnel a -> b
//  - (a, in) -> (b, out): cancel the existing flow b -> a
static void augment(int* parent, int src, int sink, int* prev, int* next, int* direct)
{
    // first pass: cancels
    for (int s = stateOf(sink, IN); parent[s] != STATE_START; s = parent[s])
    {
        int a = roomOf(parent[s]);
        int b = roomOf(s);

        if (a == b || sideOf(parent[s]) == OUT) continue;
        if (next[b] == a) next[b] = -1;
        if (prev[a] == b) prev[a] = -1;
    }
    // second pass: new flow
    for (int s = stateOf(sink, IN); parent[s] != STATE_START; s = parent[s])
    {
        int a = roomOf(parent[s]);
        int b = roomOf(s);

        if (a == b || sideOf(parent[s]) == IN) continue;
        if (a != src) next[a] = b;
        if (b != sink) prev[b] = a;
        if (a == src && b == sink) *direct = 1;
    }
}

// keep the current ordering rule: shorter than the head goes first
static bool addPath(t_list** paths, path* p)
{
    t_list* n;

    if (!p) return false;
    n = ft_lstnew(p);
    if (!n)
    {
        Pfree(p);
        return false;
    }
    if (*paths == NULL || ((path*) (*paths)->content)->len > p->len) ft_lstadd_front(paths, n);
    else ft_lstadd_back(paths, n);
    return true;
}

// build the path src -> first -> ... -> sink by following next[]
static path* buildPath(int src, int sink, int first, int* next)
{
    int   len = 2;
    path* p;

    for (int v = first; v != sink; v = next[v]) len++;
    p = Pnew(len);
    if (!p) return NULL;
    p->nodes[0] = src;
    len         = 1;
    for (int v = first; v != sink; v = next[v]) p->nodes[len++] = v;
    p->nodes[len] = sink;
    return p;
}

// Find a maximum set of paths from src to sink sharing no room (except src
// and sink), by repeated augmenting path search (Edmonds-Karp, vertex
// capacity 1).
// prev[v]/next[v]: neighbours of room v on its current path, -1 if v is free.
bool pathFinder(adjlist* adj, int V, int src, int sink, t_list** paths)
{
    int* prev   = malloc(V * sizeof(int));      // walk backward, cancel move
    int* next   = malloc(V * sizeof(int));      // walk forward, move
    int* parent = malloc(2 * V * sizeof(int));
    int  direct = 0;   // direct tunnel src-sink used, updated by augment
    int  i      = 1;
    int  w;

    if (!prev || !next || !parent)
    {
        free(prev);
        free(next);
        free(parent);
        return false;
    }
    for (int v = 0; v < V; v++) prev[v] = next[v] = -1;

    while (bfs(adj, V, src, sink, prev, next, direct, parent))
    {
        if (g_debug) printWalk(parent, sink);
        augment(parent, src, sink, prev, next, &direct);
    }

    // every neighbour of src whose prev is src starts a path
    while ((w = ALnext(adj, src, &i)) != -1)
    {
        if (w != sink && prev[w] == src) addPath(paths, buildPath(src, sink, w, next));
    }
    if (direct)
    {
        path* p = Pnew(2);
        if (p)
        {
            p->nodes[0] = src;
            p->nodes[1] = sink;
        }
        addPath(paths, p);
    }

    free(prev);
    free(next);
    free(parent);
    return (*paths != NULL);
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
    // direct src-sink tunnel: the ant is already arrived
    if (p->len == 2) g_ends++;
    // mark first room as occupied by ant
    else p->nodes[p->len + 1] = ant_id;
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
