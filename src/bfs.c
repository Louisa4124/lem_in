#include "bfs.h"

#include "queue.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

void printArr(int n, int* arr)
{
    for (int i = 0; i < n; i++) { printf("%d ", arr[i]); }
    printf("\n");
}

// true if one unit of flow already goes through the tunnel u -> w
static bool hasFlow(int from, int to, int src, int sink, int* prev, int* next, int direct)
{
    // direct link (given by augment)
    if (from == src && to == sink) return direct;
    // from an ordinary room, look at next[from]
    if (from != src && next[from] == to) return true;
    // from the src, next[src] cant have entry because there could be mutiple, so look at prev instead , look at prev[to]
    if (to != sink && prev[to] == from) return true;
    return false;
}

// mark state `to` as reached from state `from` and enqueue it
static void visit(queue* q, int* parent, int from, int to)
{
    if (parent[to] != STATE_UNSEEN) return;
    parent[to] = from;
    Qpush(q, to);
}

/*
 * Search an augmenting path from src to sink in the residual graph.
 *
 * Each room v has two states: stateOf(v, IN) and stateOf(v, OUT). A room already
 * on a path (prev[v] != -1) is full: entering it by a new tunnel only allows
 * going backward along its path (cancelling flow).
 *
 * parent: 2 * V entries, filled with the parent state of each reached state
 * (STATE_START for the start, STATE_UNSEEN if not reached). On success, walk
 * it back from stateOf(sink, IN).
 */
bool bfs(adjlist* adj, int V, int src, int sink, int* prev, int* next, int direct, int* parent)
{
    queue q;

    for (int i = 0; i < 2 * V; i++) parent[i] = STATE_UNSEEN;

    if (!Qinit(&q)) return false;

    // we do not set the in for the src room, because it has infinite capacity, ants only need to
    // leave src
    parent[stateOf(src, OUT)] = STATE_START;

    // a state stores 2 data in one int (see bfs.h):
    // room = roomOf(s)
    // side = sideOf(s)     (IN: just arrived, OUT: ready to leave)

    Qpush(&q, stateOf(src, OUT));

    while (!Qempty(&q))
    {
        int currentState = Qpop(&q);
        int currentRoom = roomOf(currentState);

        // move from IN, ant at front of room
        if (sideOf(currentState) == IN)
        {
            // free room -> cross it
            if (prev[currentRoom] == -1) visit(&q, parent, currentState, stateOf(currentRoom, OUT));
            // full room -> go back along its path (except if its src, because it will only restqrt the seqrch from the beginning (and loop))
            else if (prev[currentRoom] != src) visit(&q, parent, currentState, stateOf(prev[currentRoom], OUT));

            continue;
        }

        // move from OUT, ant leaving room
        // out: check neighbour take any tunnel with no flow on it
        int i = 1;
        int neighbourRoom;
        while ((neighbourRoom = ALnext(adj, currentRoom, &i)) != -1)
        {
            // if the cadidate isnt free, skip it
            if (neighbourRoom == src || hasFlow(currentRoom, neighbourRoom, src, sink, prev, next, direct)) continue;
            // else visit it
            visit(&q, parent, currentState, stateOf(neighbourRoom, IN));
            // we found the sink
            if (neighbourRoom == sink)
            {
                Qfree(&q);
                return true;
            }
        }

        // out: undo the unit crossing this room
        if (currentRoom != src && prev[currentRoom] != -1) visit(&q, parent, currentState, stateOf(currentRoom, IN));
    }

    Qfree(&q);
    return false;
}

/*
 * Debug: print the walk found by a successful bfs, decoded from parent[].
 *
 * First line: the states met when following parent[] from (sink, IN) back to
 * the start state, which is the order augment() reads them.
 * Second line: the rooms of the same walk read forward. `-` is a tunnel
 * taken, `~` is a cancel step (walking an existing path backward).
 */
void printWalk(int* parent, int sink)
{
    int  n = 0;
    int* states;

    if (parent[stateOf(sink, IN)] == STATE_UNSEEN)
    {
        printf("walk: none\n");
        return;
    }

    printf("backward: ");
    for (int s = stateOf(sink, IN); s != STATE_START; s = parent[s])
    {
        printf("(%d,%s) ", roomOf(s), sideOf(s) == IN ? "IN" : "OUT");
        n++;
    }
    printf("\n");

    // store the chain to read it in the other direction
    states = malloc(n * sizeof(int));
    if (!states) return;
    for (int s = stateOf(sink, IN), i = n - 1; s != STATE_START; s = parent[s]) states[i--] = s;

    printf("forward:  %d", roomOf(states[0]));
    for (int i = 1; i < n; i++)
    {
        // a step inside one room (IN <-> OUT) does not change room
        if (roomOf(states[i]) == roomOf(states[i - 1])) continue;
        // leaving from an IN side to another room is a cancel step
        printf("%c%d", sideOf(states[i - 1]) == IN ? '~' : '-', roomOf(states[i]));
    }
    printf("\n");
    free(states);
}
