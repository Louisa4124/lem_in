#include "adjlist.h"
#include "bfs.h"
#include "libft.h"
#include "path.h"
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

// add the tunnel a -> b to the flow. src has no next[] and sink no prev[]
// (several paths share them), so a src -> sink tunnel only sets direct
static void addTunnel(int a, int b, int src, int sink, int* prev, int* next, int* direct)
{
    if (a == src && b == sink) *direct = 1;
    if (a != src) next[a] = b;
    if (b != sink) prev[b] = a;
}

// remove the tunnel a -> b from the flow
static void removeTunnel(int a, int b, int* prev, int* next)
{
    next[a] = -1;
    prev[b] = -1;
}

// Write the walk found by bfs (parent[]) into the flow.
// Removals go first: after walking a path backward, the walk leaves that
// room by a new tunnel, and a removal done afterwards would erase it.
static void augment(int* parent, int src, int sink, int* prev, int* next, int* direct)
{
    for (int s = stateOf(sink, IN); parent[s] != STATE_START; s = parent[s])
    {
        // a cancel step from room x back to room y undoes the tunnel y -> x
        if (isCancelStep(parent[s], s)) removeTunnel(roomOf(s), roomOf(parent[s]), prev, next);
    }
    for (int s = stateOf(sink, IN); parent[s] != STATE_START; s = parent[s])
    {
        if (isForwardStep(parent[s], s))
            addTunnel(roomOf(parent[s]), roomOf(s), src, sink, prev, next, direct);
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
        printWalk(parent, sink);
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
