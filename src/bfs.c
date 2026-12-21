#include "adjency.h"
#include "queue.h"
#include <stdbool.h>
#include <stdio.h>

void printArr(int n, int* arr)
{
    for (int i = 0; i < n; i++) { printf("%d ", arr[i]); }
    printf("\n");
}

// true if one unit of flow already goes through the tunnel u -> w
static bool hasFlow(int u, int w, int src, int sink, int* prev, int* next, int direct)
{
    if (u == src && w == sink) return direct;
    if (u != src && next[u] == w) return true;
    if (w != sink && prev[w] == u) return true;
    return false;
}

// mark state `to` as reached from state `from` and enqueue it
static void visit(queue* q, int* parent, int from, int to)
{
    if (parent[to] != -2) return;
    parent[to] = from;
    Qpush(q, to);
}

/*
 * Search an augmenting path from src to sink in the residual graph.
 *
 * Each room v has two states: in (2 * v) and out (2 * v + 1). A room already
 * on a path (prev[v] != -1) is full: entering it by a new tunnel only allows
 * going backward along its path (cancelling flow).
 *
 * parent: 2 * V entries, filled with the parent state of each reached state
 * (-1 for the start, -2 if not reached). On success, walk it back from
 * state (sink, in) = 2 * sink.
 */
bool bfs(adjacency* adj, int V, int src, int sink, int* prev, int* next, int direct, int* parent)
{
    queue q;

    for (int i = 0; i < 2 * V; i++) parent[i] = -2;

    if (!Qinit(&q)) return false;


    // we do not set the in for the src room, because it has infinite capacity, ants only need to leave src
    parent[2 * src + 1] = -1;

    // store 2 data in one state:
    // room = q / 2     (old state)
    // side = q % 2     (0 = in, just arrived, 1 = out, ready to leave)

    Qpush(&q, 2 * src + 1);

    while (!Qempty(&q))
    {
        int s = Qpop(&q);
        int u = s / 2;

        if (s % 2 == 0)
        {
            // side = in
            // free room -> cross it
            if (prev[u] == -1) visit(&q, parent, s, 2 * u + 1);
            // full room -> go back along its path
            else if (prev[u] != src) visit(&q, parent, s, 2 * prev[u] + 1);
            continue;
        }

        // out: take any tunnel with no flow on it
        int i = 1;
        int w;
        while ((w = AgetNextAdj(adj, u, &i)) != -1)
        {
            if (w == src || hasFlow(u, w, src, sink, prev, next, direct)) continue;
            visit(&q, parent, s, 2 * w);
            if (w == sink)
            {
                Qfree(&q);
                return true;
            }
        }
        // out: undo the unit crossing this room
        if (u != src && prev[u] != -1) visit(&q, parent, s, 2 * u);
    }

    Qfree(&q);
    return false;
}
