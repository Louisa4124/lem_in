#ifndef BFS_H
#define BFS_H

#include "adjlist.h"
#include <stdbool.h>

/*
 * A bfs state is a (room, side) pair packed in one int: 2 * room + side.
 * IN: just arrived in the room, OUT: ready to leave it.
 */
enum { IN, OUT };

static inline int stateOf(int room, int side) { return 2 * room + side; }
static inline int roomOf(int state) { return state / 2; }
static inline int sideOf(int state) { return state % 2; }

/* steps of the walk found by bfs that change room */
static inline bool isForwardStep(int from, int to) {
  return roomOf(from) != roomOf(to) && sideOf(from) == OUT;
}
static inline bool isCancelStep(int from, int to) {
  return roomOf(from) != roomOf(to) && sideOf(from) == IN;
}

/* parent[] values for states that have no parent state */
#define STATE_START -1  // the start state (src, OUT)
#define STATE_UNSEEN -2 // not reached by the search

bool bfs(adjlist *adj, int V, int src, int sink, int *prev, int *next,
         int direct, int *parent);
void printWalk(int *parent, int sink);

#endif
