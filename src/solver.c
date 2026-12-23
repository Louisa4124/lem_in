#include "adjlist.h"
#include "bfs.h"
#include "libft.h"
#include "path.h"
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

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

// insert p in the list, kept sorted by increasing length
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
    while (*paths && ((path*) (*paths)->content)->len <= p->len) paths = &(*paths)->next;
    n->next = *paths;
    *paths  = n;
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

// Build the list of disjoint paths described by the current flow
// (prev/next/direct), sorted by increasing length. On allocation failure the
// list is cleared and false is returned.
static bool
collectPaths(adjlist* adj, int src, int sink, int* next, int* prev, int direct, t_list** paths)
{
    int  i  = 1;
    bool ok = true;
    int  w;

    *paths = NULL;
    // every neighbour of src whose prev is src starts a path
    while (ok && (w = ALnext(adj, src, &i)) != -1)
    {
        if (w != sink && prev[w] == src) ok = addPath(paths, buildPath(src, sink, w, next));
    }
    if (ok && direct)
    {
        path* p = Pnew(2);

        if (p)
        {
            p->nodes[0] = src;
            p->nodes[1] = sink;
        }
        ok = addPath(paths, p);
    }
    if (!ok) ft_lstclear(paths, VVCAST Pfree);
    return ok;
}

// Number of turns needed to bring `ants` ants to the sink using the disjoint
// paths of `paths` (sorted by increasing length).
//
// With the j shortest paths, of lengths L1 <= ... <= Lj (in tunnels), a path
// i can deliver T - Li + 1 ants in T turns, so T is the smallest value with
//   sum(T - Li + 1) >= ants   <=>   T = ceil((ants + sum(Li)) / j) - 1
// which is only meaningful while T >= Lj (the j-th path delivers at least one
// ant); once that fails, longer paths cannot help either. The result is the
// best T over j.
// A direct src-sink tunnel has no room to wait for: every ant crosses it in
// the same turn.
int pathsTurns(t_list* paths, int ants)
{
    int best = -1;
    int sum  = 0;
    int j    = 0;

    if (ants <= 0) return 0;
    for (; paths; paths = paths->next)
    {
        int L = ((path*) paths->content)->len - 1;
        int t;

        if (L == 1) return 1;
        sum += L;
        j++;
        t = (ants + sum + j - 1) / j - 1;
        if (t < L) break;
        if (best == -1 || t < best) best = t;
    }
    return best;
}

// Find the set of paths from src to sink sharing no room (except src and
// sink) that brings `ants` ants to the sink in the fewest turns.
//
// Augmenting paths are searched repeatedly (Edmonds-Karp, vertex capacity 1).
// After each augmentation the flow describes one more disjoint path; that set
// is scored with pathsTurns and the best one is kept (the first one on ties,
// i.e. the one with fewer paths). Every augmentation is evaluated up to the
// max flow: the turn count is not guaranteed to be monotonic in the number
// of paths, so there is no early stop.
// prev[v]/next[v]: neighbours of room v on its current path, -1 if v is free.
bool pathFinder(adjlist* adj, int V, int src, int sink, int ants, t_list** paths)
{
    int*    prev      = malloc(V * sizeof(int));
    int*    next      = malloc(V * sizeof(int));
    int*    parent    = malloc(2 * V * sizeof(int));
    int     direct    = 0;   // direct tunnel src-sink used
    int     bestTurns = -1;
    t_list* set;

    *paths = NULL;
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
        int turns;

        printWalk(parent, sink);
        augment(parent, src, sink, prev, next, &direct);
        if (!collectPaths(adj, src, sink, next, prev, direct, &set))
        {
            ft_lstclear(paths, VVCAST Pfree);
            break;
        }
        turns = pathsTurns(set, ants);
        if (*paths == NULL || turns < bestTurns)
        {
            ft_lstclear(paths, VVCAST Pfree);
            *paths    = set;
            bestTurns = turns;
        }
        else ft_lstclear(&set, VVCAST Pfree);
    }

    free(prev);
    free(next);
    free(parent);
    return (*paths != NULL);
}

// Number of ants to send on each path so that everything is done in `turns`
// turns: paths are filled from the shortest, each one up to the number of
// ants it can deliver in time (turns - L + 1). The shortest path always gets
// its full share, so the last turn is exactly `turns`.
static int* quotas(t_list* paths, int ants, int turns)
{
    int* q = malloc((ft_lstsize(paths) + 1) * sizeof(int));

    if (!q) return NULL;
    for (int k = 0; paths; paths = paths->next, k++)
    {
        int L = ((path*) paths->content)->len - 1;

        // direct tunnel: no room in between, no limit per turn
        if (L == 1) q[k] = ants;
        else if (turns - L + 1 <= 0) q[k] = 0;
        else if (turns - L + 1 < ants) q[k] = turns - L + 1;
        else q[k] = ants;
        ants -= q[k];
    }
    return q;
}

// move every ant of the path one room forward, starting from the end
// returns the number of ants that reached the sink
static int advance(path* p)
{
    int ends = 0;

    for (int i = p->len - 2; i > 0; i--)
    {
        int ant = p->nodes[i + p->len];

        if (!ant) continue;
        printf("L%d-%d ", ant, p->nodes[i + 1]);
        p->nodes[i + p->len] = 0;
        if (i + 1 == p->len - 1) ends++;
        else p->nodes[i + 1 + p->len] = ant;
    }
    return ends;
}

// send the next ant(s) on the path if it still has some to receive
// returns the number of ants that reached the sink (direct tunnel only)
static int dispatchAnts(path* p, int* quota, int* ant_id)
{
    int ends = 0;

    if (p->len == 2)
    {
        for (; *quota > 0; (*quota)--, ends++) printf("L%d-%d ", (*ant_id)++, p->nodes[1]);
        return ends;
    }
    if (*quota <= 0) return 0;
    printf("L%d-%d ", *ant_id, p->nodes[1]);
    p->nodes[p->len + 1] = (*ant_id)++;
    (*quota)--;
    return 0;
}

void pathRunner(t_list* paths, int ants)
{
    int  turns  = pathsTurns(paths, ants);
    int* quota  = quotas(paths, ants, turns);
    int  ant_id = 1;
    int  ends   = 0;

    printf("\nants: %d\nturns: %d\n\n", ants, turns);
    if (!quota) return;
    while (ends < ants)
    {
        int k = 0;

        for (t_list* l = paths; l; l = l->next, k++)
        {
            ends += advance(l->content);
            ends += dispatchAnts(l->content, &quota[k], &ant_id);
        }
        printf("\n");
    }
    printf("\n");
    free(quota);
}
