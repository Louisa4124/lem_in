# How the lem_in solver works

This document explains the solver in `src/bfs.c` and `src/solver.c`: how it finds
paths that share no room, and how it picks the set of paths that brings K ants to
the end in the fewest turns.

All code snippets are copied from the current source (shortened with `...`).
Traces marked **(run)** were produced by compiling the code and running it;
traces marked **(read)** were derived by hand from the code. See
[section 11](#11-how-the-traces-were-checked) for details.

## Contents

1. [The problem](#1-the-problem)
2. [Why the greedy approach fails](#2-why-the-greedy-approach-fails)
3. [Data structures](#3-data-structures)
4. [The search: a BFS over (room, side) states](#4-the-search-a-bfs-over-room-side-states)
5. [`augment`: applying the walk to `prev` and `next`](#5-augment-applying-the-walk-to-prev-and-next)
6. [Rebuilding the paths from `next`](#6-rebuilding-the-paths-from-next)
7. [Choosing the best set of paths for K ants](#7-choosing-the-best-set-of-paths-for-k-ants)
8. [Distributing and moving the ants](#8-distributing-and-moving-the-ants)
9. [Complexity](#9-complexity)
10. [Known limitations and oddities](#10-known-limitations-and-oddities)
11. [How the traces were checked](#11-how-the-traces-were-checked)
12. [Making the adjacency list faster](#12-making-the-adjacency-list-faster)

Vocabulary used throughout:

| Term | Meaning |
|---|---|
| room | a node of the ant farm, identified by an integer `0 .. V-1` |
| tunnel | a link between two rooms, usable in both directions |
| start / end | the two special rooms (`src` / `sink` in the code) |
| path | a list of rooms from start to end, each joined to the next by a tunnel |
| flow | the current set of paths, as stored in `prev` / `next` / `direct` |
| state | a pair (room, side) explored by the BFS |
| side | `in` (0) or `out` (1): where the search stands relative to a room |
| walk | the sequence of states the BFS found from start to end (the "augmenting path" of the literature) |

---

## 1. The problem

The farm is a set of rooms joined by tunnels. All ants begin in the start room
and must reach the end room. Each turn, every ant may move through one tunnel to
a neighbouring room. A room other than start and end can hold **one ant at a
time**. The goal is to finish in the fewest turns.

### Why this is a "disjoint paths" problem

If two ants follow the same path one behind the other, they never collide: the
second ant simply stays one room behind. Collisions only happen where two
*different* paths meet in the same room. So the simple way to guarantee the
one-ant-per-room rule is to use paths that share **no room** except start and
end. Such paths are called *vertex-disjoint*. Every path then works as an
independent conveyor belt: one ant enters per turn, one ant leaves per turn.

### Why it is a max-flow problem with room capacity 1

Imagine one unit of water per path, flowing from start to end. "Each room
belongs to at most one path" is the same as "each room lets at most one unit
through", i.e. each room has capacity 1. Finding as many disjoint paths as
possible is finding the largest amount of flow under that rule: a max-flow
problem. The method used here is the classic one (Edmonds-Karp): repeatedly
search with a BFS for a way to add one more unit, until the search fails.

### Why max flow alone is not the answer

More paths are not always better. The maximum number of disjoint paths may
force every path to be long, while a smaller set contains a short path. With
few ants, the short path alone wins. `ex_4` in `src/main.c` shows it:

```
  [0]---[6]---[7]
   |           |
  [1]---------[2]
   |           |
  [3]-[4]-[8]-[5]
```

Start is 0, end is 5. The short path `0-1-2-5` (3 tunnels) uses room 1 and
room 2. The only way to have two disjoint paths is `0-6-7-2-5` (4 tunnels) and
`0-1-3-4-8-5` (5 tunnels). One ant needs 3 turns on the short path but 4 turns
with the two-path set. With 5 ants it is the other way round: 7 turns against 6
(**run**, see [section 7](#7-choosing-the-best-set-of-paths-for-k-ants)).

So the solver does not just compute the max flow. After *each* added path it
scores the current set for K ants and keeps the best one.

---

## 2. Why the greedy approach fails

The greedy idea is: run a BFS, get the shortest path, forbid its rooms, run a
BFS again, and so on. Here it is on `ex_3` (start 0, end 7):

```mermaid
graph LR
  r0(["0 start"]) --- r1["1"]
  r0 --- r3["3"]
  r1 --- r2["2"]
  r1 --- r5["5"]
  r2 --- r4["4"]
  r2 --- r7(["7 end"])
  r3 --- r4
  r5 --- r6["6"]
  r6 --- r7
```

The first BFS finds the shortest path `0-1-2-7`. Rooms 1 and 2 are now
forbidden. What is left from the start is `0-3-4`, and room 4 only leads to
room 2 (forbidden) or back to 3. The second BFS fails: greedy ends with **one**
path (**read**).

Yet two disjoint paths exist: `0-1-5-6-7` and `0-3-4-2-7`. Greedy missed them
because its first choice took room 1 *and* room 2, one from each of the two
good paths, and it can never take a decision back.

The fix is to let a later search **undo part of an earlier path**. That is what
"cancelling flow" means, and it is the whole difference between the simple BFS
and the one in `src/bfs.c`.

---

## 3. Data structures

### `adjlist`: who is next to whom

```c
typedef struct {
  int n; // number of nodes
  int *nodes;
} adjlist;
```
*(include/adjlist.h)*

`nodes` is one block of `n * n` ints (`ALnew`: `calloc(n * n, sizeof(int))`),
used as `n` rows of `n` ints. In row `i`, cell 0 holds the **number of
neighbours** of room `i`, and cells 1, 2, ... hold the neighbours themselves.
For `ex_3`, row 1 is `3, 0, 2, 5, 0, 0, 0, 0`: room 1 has three neighbours,
0, 2 and 5.

The solver reads a row with `ALnext`, with a counter it owns that starts
at **1** (because cell 0 is the count):

```c
int ALnext(adjlist* a, int nid, int* counter)
{
    ...
    // node has no more adjacent node
    if (*counter > a->nodes[nid * a->n]) return -1;

    return a->nodes[nid * a->n + (*counter)++];
}
```
*(src/adjlist.c:ALnext)*

Each tunnel is stored twice, once in each row (`main` calls `ALadd` in
both directions), because a tunnel can be walked both ways. `ALadd` refuses a
neighbour that is already in the row (`ALhas` scans the row first), so a
tunnel listed twice in a map is stored only once. Section 12 looks at the
cost of that scan.

### `queue`: the BFS waiting line

An int FIFO (`Qinit`, `Qpush`, `Qpop`, `Qempty`, `Qfree` in `src/queue.c`). It
is a circular buffer that starts with `QUEUE_CAP` (50) slots and doubles when
full (`QUEUE_REALLOC` is defined). The BFS stores *states* in it, not rooms
(see section 4).

### `path`: rooms in the first half, ants in the second half

```c
typedef struct s_path {
  int len;
  int *nodes;
} path;
```
*(include/path.h)*

`len` is the number of **rooms** on the path, start and end included. `Pnew`
allocates twice that: `p->nodes = calloc(2 * len, sizeof(int));`
*(src/path.c:Pnew)*.

- `nodes[0 .. len-1]` are the room ids, in order, from start to end.
- `nodes[len .. 2*len-1]` are ant ids: `nodes[len + i]` is the ant currently
  standing in room `nodes[i]`, or 0 if that room is empty. Ant ids start at 1,
  so 0 can mean "nobody".

For the path `0-1-2-7` (`len` = 4) with ant 2 in room 1 and ant 1 in room 2:

| index | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|---|
| meaning | room | room | room | room | ant in 0 | ant in 1 | ant in 2 | ant in 7 |
| value | 0 | 1 | 2 | 7 | 0 | 2 | 1 | 0 |

The ant slots of start and end (index 4 and 7 here) are never used.

Beware of three different "lengths" in the code: `p->len` counts rooms (4),
`pathsTurns` and `quotas` use `L = len - 1`, the number of tunnels (3), and
`Pprint` prints `len - 2`, the number of intermediate rooms (2).

### `prev[]` and `next[]`: the current flow

These two arrays of `V` ints, allocated in `pathFinder`, describe the current
set of paths, one entry per room:

- `prev[v]` = the room that comes **just before** `v` on the path that goes
  through `v`, or `-1` if no path goes through `v`.
- `next[v]` = the room that comes **just after** `v` on that path, or `-1`.

They are room ids, not capacities. With the single path `0-1-2-7`:

| room | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|---|
| `prev` | -1 | 0 | 1 | -1 | -1 | -1 | -1 | -1 |
| `next` | -1 | 2 | 7 | -1 | -1 | -1 | -1 | -1 |

Start and end are never given a `prev`/`next` (many paths go through them, a
single int could not describe that): their entries stay `-1`.

**Why `prev[u] != -1` means "room `u` is full".** A room has capacity 1: at
most one path may use it. There is no capacity counter anywhere in the code,
and none is needed. If a path goes through `u`, then some room comes before `u`
on that path, so `prev[u]` holds that room's id and is not `-1`. If no path
goes through `u`, `prev[u]` is `-1`. So:

```
prev[u] == -1   <=>  no path uses u   <=>  remaining capacity 1  (free)
prev[u] != -1   <=>  one path uses u  <=>  remaining capacity 0  (full)
```

"Has a predecessor" and "is full" are the same fact, because one path is the
maximum. `prev[u]` simply gives extra information on top of the yes/no: *which*
room to go back to if we want to undo that path.

### `direct`

An int (0 or 1) telling whether the tunnel that joins start and end directly,
if it exists, is used. It needs its own variable because that path has no
intermediate room, so nothing in `prev`/`next` could record it.

### `parent[]`: how the BFS remembers its way

An array of `2 * V` ints, one per **state** (section 4). `parent[s]` is the
state from which the BFS reached state `s`. Two special values: `-2` means
"not reached yet", `-1` marks the starting state. After a successful search,
following `parent` backwards from the end gives the walk that was found.

---

## 4. The search: a BFS over (room, side) states

### Why a room needs two states

In the simple BFS, "I am at room `u`" is enough information: from `u` you may
go to any neighbour. Once paths exist and rooms can be full, it is not enough
any more. What you may do at a full room depends on **how you got there**.

Take `ex_3` after the first path `0-1-2-7`, and look at room 2, which is full:

- If the search arrives at room 2 **through a new tunnel** (from room 4), it
  brings a second unit into a room that already carries one. That is not
  allowed to continue freely to room 7. The only legal thing to do is to push
  the old unit out the way it came: go back to room 1, undoing `1 -> 2`.
- If the search arrives at room 1 **by undoing** `1 -> 2`, the situation is
  different. Room 1 still receives its unit from room 0, but that unit no
  longer has anywhere to go. Room 1 is free to send it through any other
  tunnel, for example to room 5.

Same kind of room (full), two different sets of allowed moves. So the BFS must
distinguish them, and it does so with a **side**:

- side `in` (0): "a unit has just arrived at the door of this room";
- side `out` (1): "a unit is ready to leave this room".

You can picture each room as two half-rooms joined by an internal one-way
corridor that lets one unit through. That corridor *is* the capacity 1 of the
room:

```mermaid
graph LR
  a["other rooms"] -->|"tunnel"| vin["v in"]
  vin -->|"internal corridor, capacity 1"| vout["v out"]
  vout -->|"tunnel"| b["other rooms"]
```

- Crossing a **free** room is going `in -> out` through the corridor.
- A **full** room has its corridor already taken, so from `in` you cannot
  reach `out`. You can only walk backwards along the path that fills it.

This trick is called *node splitting*. The code does not build the split graph
in memory; it only *behaves* as if it existed, by tracking the side.

Rooms 1 and 2 of `ex_3` in the split view, with the first path drawn as thick
arrows:

```mermaid
graph LR
  s(["0 out"]) ==> i1["1 in"]
  i1 ==> o1["1 out"]
  o1 ==> i2["2 in"]
  i2 ==> o2["2 out"]
  o2 ==> e(["7 in"])
  o4["4 out"] -->|"new tunnel"| i2
  i2 -.->|"cancel 1 to 2"| o1
  o1 -->|"new tunnel"| i5["5 in"]
```

The dotted arrow is the cancel move: arriving at `2 in` by a new tunnel, the
search steps back to `1 out`, and from there leaves through a tunnel that
carries nothing.

### Packing a state into one int

The queue and `parent` hold plain ints, so a (room, side) pair is packed into
a single number:

```
s = 2 * room + side        side: 0 = in, 1 = out
```

Each room gets two consecutive numbers: the even one is its `in` state, the
odd one its `out` state.

| room | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|---|
| `in` state (`2 * room`) | 0 | 2 | 4 | 6 | 8 | 10 | 12 | 14 |
| `out` state (`2 * room + 1`) | 1 | 3 | 5 | 7 | 9 | 11 | 13 | 15 |

To unpack, integer division and remainder undo the formula:

```
room = s / 2      (integer division: 11 / 2 = 5)
side = s % 2      (remainder:        11 % 2 = 1 -> out)
```

So state 11 is (room 5, out), state 4 is (room 2, in), state 14 is
(room 7, in). With `V` rooms there are `2 * V` states, which is why `parent`
has `2 * V` entries. In the code:

```c
        int s = Qpop(&q);
        int u = s / 2;

        if (s % 2 == 0)
        {
            ...
```
*(src/bfs.c:bfs)*

### Start of the search

```c
    for (int i = 0; i < 2 * V; i++) parent[i] = -2;
    ...
    parent[2 * src + 1] = -1;
    ...
    Qpush(&q, 2 * src + 1);
```
*(src/bfs.c:bfs)*

Every state is marked "not reached" (`-2`), then the search begins at
(start, **out**): ants only ever leave the start room, and the start has no
capacity limit, so its `in` side is never used.

### `visit`: reach a state once

```c
static void visit(queue* q, int* parent, int from, int to)
{
    if (parent[to] != -2) return;
    parent[to] = from;
    Qpush(q, to);
}
```
*(src/bfs.c:visit)*

This is the usual BFS "visited" check, done with `parent`: a state already
reached is ignored; a new one remembers where it was reached from and joins
the queue.

### `hasFlow`: is this tunnel already used in this direction?

```c
static bool hasFlow(int u, int w, int src, int sink, int* prev, int* next, int direct)
{
    if (u == src && w == sink) return direct;
    if (u != src && next[u] == w) return true;
    if (w != sink && prev[w] == u) return true;
    return false;
}
```
*(src/bfs.c:hasFlow)*

It answers "does a current path go from `u` to `w`?". Normally `next[u] == w`
and `prev[w] == u` say the same thing, but start and end have no
`prev`/`next`, hence the three cases:

1. the direct start-end tunnel: only `direct` knows;
2. `u` is an ordinary room: look at `next[u]`;
3. `u` is the start: `next[start]` does not exist, so look at `prev[w]`.

A tunnel is only tested in the direction `u -> w`. If a path uses it from `w`
to `u`, `hasFlow(u, w)` is false.

### The transitions

There are four possible moves, two from an `in` state and two from an `out`
state.

**From (u, in)**: a unit stands at the door of `u`.

```c
        if (s % 2 == 0)
        {
            // in: free room -> cross it, full room -> go back along its path
            if (prev[u] == -1) visit(&q, parent, s, 2 * u + 1);
            else if (prev[u] != src) visit(&q, parent, s, 2 * prev[u] + 1);
            continue;
        }
```
*(src/bfs.c:bfs)*

| # | condition | move | meaning |
|---|---|---|---|
| T1 | `prev[u] == -1` (free) | (u, in) -> (u, out) | cross the room through its corridor |
| T2 | `prev[u] != -1` (full) and `prev[u] != src` | (u, in) -> (`prev[u]`, out) | **cancel** the flow `prev[u] -> u`: step back one room along the old path |

If the room is full and its predecessor is the start, nothing is done:
stepping back would only return to (start, out), where the search began.

**From (u, out)**: a unit is ready to leave `u`.

```c
        // out: take any tunnel with no flow on it
        int i = 1;
        int w;
        while ((w = ALnext(adj, u, &i)) != -1)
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
```
*(src/bfs.c:bfs)*

| # | condition | move | meaning |
|---|---|---|---|
| T3 | `w` is a neighbour, not the start, and `u -> w` carries no flow | (u, out) -> (w, in) | send a unit through the tunnel `u -> w` |
| T4 | `u` is full and is not the start | (u, out) -> (u, in) | go backwards through the room's own corridor, to continue cancelling further up its path |

As soon as T3 reaches the end room, the search stops and returns `true`: BFS
order guarantees that this is a walk with the fewest state-to-state steps.

Notice that an (u, out) state of a full room can only be reached by a cancel
(T2 coming from the room after `u`). That is why leaving it by a fresh tunnel
is legal: the unit that used to leave `u` towards `next[u]` has just been
cancelled, so `u` has a unit to spare.

### Trace of the first search on `ex_3` (run)

No path exists yet: every `prev` is `-1`, so only T1 and T3 can apply and the
search behaves like a normal BFS where each room takes two steps. Neighbour
order comes from the adjacency rows printed by the program:
`0: [1] [3]`, `1: [0] [2] [5]`, `2: [1] [4] [7]`, `3: [0] [4]`, `4: [2] [3]`,
`5: [1] [6]`, `6: [5] [7]`, `7: [2] [6]`.

| step | popped state | what happens | queue afterwards |
|---|---|---|---|
| 0 | | push 1 = (0, out) | 1 |
| 1 | 1 = (0, out) | T3 to 2 = (1, in); T3 to 6 = (3, in) | 2 6 |
| 2 | 2 = (1, in) | free, T1 to 3 = (1, out) | 6 3 |
| 3 | 6 = (3, in) | free, T1 to 7 = (3, out) | 3 7 |
| 4 | 3 = (1, out) | 0 is the start, skipped; T3 to 4 = (2, in); T3 to 10 = (5, in) | 7 4 10 |
| 5 | 7 = (3, out) | T3 to 8 = (4, in) | 4 10 8 |
| 6 | 4 = (2, in) | free, T1 to 5 = (2, out) | 10 8 5 |
| 7 | 10 = (5, in) | free, T1 to 11 = (5, out) | 8 5 11 |
| 8 | 8 = (4, in) | free, T1 to 9 = (4, out) | 5 11 9 |
| 9 | 5 = (2, out) | (1, in) and (4, in) already reached; T3 to 14 = (7, in): end reached, return `true` | |

`parent` at the end (**run**):

| state | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `parent` | -2 | -1 | 1 | 2 | 3 | 4 | 1 | 6 | 7 | 8 | 3 | 10 | -2 | -2 | 5 | -2 |

Walking back from state 14: `14 <- 5 <- 4 <- 3 <- 2 <- 1`, that is
(0, out), (1, in), (1, out), (2, in), (2, out), (7, in): the path `0-1-2-7`.

### Trace of the second search on `ex_3` (run)

Now the flow is the path `0-1-2-7`: `prev[1] = 0`, `prev[2] = 1`,
`next[1] = 2`, `next[2] = 7`. Rooms 1 and 2 are full.

| step | popped state | what happens | queue afterwards |
|---|---|---|---|
| 0 | | push 1 = (0, out) | 1 |
| 1 | 1 = (0, out) | tunnel 0 -> 1 has flow (`prev[1] == 0`), skipped; T3 to 6 = (3, in) | 6 |
| 2 | 6 = (3, in) | free, T1 to 7 = (3, out) | 7 |
| 3 | 7 = (3, out) | T3 to 8 = (4, in) | 8 |
| 4 | 8 = (4, in) | free, T1 to 9 = (4, out) | 9 |
| 5 | 9 = (4, out) | tunnel 4 -> 2 has no flow: T3 to 4 = (2, in); (3, in) already reached | 4 |
| 6 | 4 = (2, in) | **room 2 is full** (`prev[2] == 1`): T2 to 3 = (1, out), cancelling 1 -> 2 | 3 |
| 7 | 3 = (1, out) | 0 skipped; tunnel 1 -> 2 has flow (`next[1] == 2`), skipped; T3 to 10 = (5, in); room 1 is full: T4 to 2 = (1, in) | 10 2 |
| 8 | 10 = (5, in) | free, T1 to 11 = (5, out) | 2 11 |
| 9 | 2 = (1, in) | room 1 is full and `prev[1]` is the start: nothing | 11 |
| 10 | 11 = (5, out) | (1, in) already reached; T3 to 12 = (6, in) | 12 |
| 11 | 12 = (6, in) | free, T1 to 13 = (6, out) | 13 |
| 12 | 13 = (6, out) | (5, in) already reached; T3 to 14 = (7, in): end reached, return `true` | |

Step 6 is the one the greedy approach cannot do. Arriving at room 2 from
room 4, the search finds it full, and instead of giving up it steps back to
(1, out). Step 7 then leaves room 1 by another tunnel.

`parent` at the end (**run**):

| state | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `parent` | -2 | -1 | 3 | 4 | 9 | -2 | 1 | 6 | 7 | 8 | 3 | 10 | 11 | 12 | 13 | -2 |

Walking back from state 14: `14 <- 13 <- 12 <- 11 <- 10 <- 3 <- 4 <- 9 <- 8 <- 7 <- 6 <- 1`.
Read forwards, the walk is:

```
(0,out) (3,in) (3,out) (4,in) (4,out) (2,in) (1,out) (5,in) (5,out) (6,in) (6,out) (7,in)
   1       6      7       8      9       4      3      10     11      12     13      14
                                         \______/
                                      cancel of 1 -> 2
```

Note that state 5 = (2, out) was **not** reached (`-2`): the search never went
*through* room 2, it only bounced off its door.

### Third search on `ex_3` (run)

Only (0, out) is popped: tunnels 0 -> 1 and 0 -> 3 both carry flow now. The
queue is empty, `bfs` returns `false`, and `pathFinder` stops. Two is the
maximum number of disjoint paths.

---

## 5. `augment`: applying the walk to `prev` and `next`

The BFS only *found* a walk; it changed nothing. `augment` reads the walk
backwards through `parent` and updates the flow.

### Forward steps and cancel steps

Look at each pair of consecutive states `parent[s] -> s`, with rooms
`a = roomOf(parent[s])` and `b = roomOf(s)`:

| step | sides | transition | effect |
|---|---|---|---|
| inside one room (`a == b`) | in -> out or out -> in | T1, T4 | nothing to record |
| **forward step** | (a, **out**) -> (b, in) | T3 | new flow on the tunnel `a -> b` |
| **cancel step** | (a, **in**) -> (b, out) | T2 | remove the existing flow `b -> a` |

The side of the *first* state tells the two apart: leaving from an `out` side
is a forward step, leaving from an `in` side to another room is a cancel step.
`isForwardStep(parent[s], s)` and `isCancelStep(parent[s], s)` in
`include/bfs.h` make exactly this test.

### The two passes

```c
static void addTunnel(int a, int b, int src, int sink, int* prev, int* next, int* direct)
{
    if (a == src && b == sink) *direct = 1;
    if (a != src) next[a] = b;
    if (b != sink) prev[b] = a;
}

static void removeTunnel(int a, int b, int* prev, int* next)
{
    next[a] = -1;
    prev[b] = -1;
}

static void augment(int* parent, int src, int sink, int* prev, int* next, int* direct)
{
    for (int s = stateOf(sink, IN); parent[s] != STATE_START; s = parent[s])
    {
        if (isCancelStep(parent[s], s)) removeTunnel(roomOf(s), roomOf(parent[s]), prev, next);
    }
    for (int s = stateOf(sink, IN); parent[s] != STATE_START; s = parent[s])
    {
        if (isForwardStep(parent[s], s))
            addTunnel(roomOf(parent[s]), roomOf(s), src, sink, prev, next, direct);
    }
}
```
*(src/solver.c:addTunnel, removeTunnel, augment; comments left out)*

Both loops walk the same chain, from (end, in) = `stateOf(sink, IN)` back to
the starting state (the one whose `parent` is `STATE_START`).

- The **first pass** keeps only the cancel steps and erases the cancelled
  tunnel `b -> a` from both arrays (`removeTunnel(b, a)`).
- The **second pass** keeps only the forward steps and writes the new tunnel
  `a -> b` into both arrays (`addTunnel(a, b)`, which skips the entries of
  start and end, since they have none, and sets `direct` for the start-end
  tunnel).

`removeTunnel` needs no test. A cancel step `(a, in) -> (b, out)` is only made
by T2, which goes to `b = prev[a]` and never to the start, so `prev[a] == b`
holds. `augment` always writes and erases both halves of a tunnel together,
so for two ordinary rooms `prev[a] == b` and `next[b] == a` mean the same
thing, and `next[b] == a` holds too.

The reason for two passes is that one room can be touched by both kinds of
step. In `ex_3`, room 2 loses its predecessor 1 (cancel) and gains the
predecessor 4 (forward); room 1 loses its successor 2 and gains the
successor 5. This always happens: after a cancel step back to room `b`, the
walk leaves `b` by a new tunnel. Reading the walk from the end, that new
tunnel comes first, so in a single pass the cancel would then erase
`next[b]` just after it was written. Doing every erasure first and every write
afterwards rules this out. The order of the passes is the only protection:
with the two passes swapped, the second search on `ex_3` corrupts the flow
and `pathFinder` never stops.

### On `ex_3`, second walk (run for the arrays, read for the step list)

Steps of the walk, in the order `augment` meets them (from the end backwards):

| `parent[s] -> s` | rooms `a -> b` | kind | pass 1 | pass 2 |
|---|---|---|---|---|
| 13 -> 14 | 6 -> 7 | forward | | `next[6] = 7` |
| 12 -> 13 | 6 -> 6 | inside | | |
| 11 -> 12 | 5 -> 6 | forward | | `next[5] = 6`, `prev[6] = 5` |
| 10 -> 11 | 5 -> 5 | inside | | |
| 3 -> 10 | 1 -> 5 | forward | | `next[1] = 5`, `prev[5] = 1` |
| 4 -> 3 | 2 -> 1 | **cancel** | `next[1] = -1`, `prev[2] = -1` | |
| 9 -> 4 | 4 -> 2 | forward | | `next[4] = 2`, `prev[2] = 4` |
| 8 -> 9 | 4 -> 4 | inside | | |
| 7 -> 8 | 3 -> 4 | forward | | `next[3] = 4`, `prev[4] = 3` |
| 6 -> 7 | 3 -> 3 | inside | | |
| 1 -> 6 | 0 -> 3 | forward | | `prev[3] = 0` |

Before:

| room | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|---|
| `prev` | -1 | 0 | 1 | -1 | -1 | -1 | -1 | -1 |
| `next` | -1 | 2 | 7 | -1 | -1 | -1 | -1 | -1 |

After:

| room | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|---|
| `prev` | -1 | 0 | **4** | **0** | **3** | **1** | **5** | -1 |
| `next` | -1 | **5** | 7 | **4** | **2** | **6** | **7** | -1 |

Two entries were never touched: `prev[1] = 0` and `next[2] = 7`. They are the
pieces of the old path that survive.

### Cancelling flow is a tail swap

"Cancelling flow" sounds abstract, but nothing is destroyed. Cut the old path
and the new walk at the cancelled tunnel `1 -> 2`:

```
old path :  0 - 1   | 2 - 7            head: 0-1        tail: 2-7
new walk :  0 - 3 - 4 - 2 | 1 - 5 - 6 - 7
            head: 0-3-4-2              tail: 1-5-6-7 (starts where the old head stops)
```

The new walk arrives at room 2 (where the old tail begins) and leaves from
room 1 (where the old head ends). Removing the tunnel `1 -> 2` and gluing the
pieces the other way round gives two complete paths:

```
old head + new tail :  0 - 1 - 5 - 6 - 7
new head + old tail :  0 - 3 - 4 - 2 - 7
```

The two paths **swapped their tails**. The old path keeps its beginning and
gets a new ending; the new path takes over the old ending. One tunnel
(`1 -> 2`) is no longer used by anyone.

Before the second `augment`: one path (thick), and the tunnels the walk will
add (thin) or cancel (dotted).

```mermaid
graph LR
  r0(["0 start"]) ==> r1["1"]
  r1 ==>|"cancelled"| r2["2"]
  r2 ==> r7(["7 end"])
  r0 --> r3["3"]
  r3 --> r4["4"]
  r4 --> r2
  r1 --> r5["5"]
  r5 --> r6["6"]
  r6 --> r7
```

After: two disjoint paths, and the tunnel between 1 and 2 is unused.

```mermaid
graph LR
  r0(["0 start"]) ==>|"path A"| r1["1"]
  r1 ==>|"path A"| r5["5"]
  r5 ==>|"path A"| r6["6"]
  r6 ==>|"path A"| r7(["7 end"])
  r0 -->|"path B"| r3["3"]
  r3 -->|"path B"| r4["4"]
  r4 -->|"path B"| r2["2"]
  r2 -->|"path B"| r7
  r1 -.-|"unused"| r2
```

If a walk cancels several consecutive tunnels of an old path (T2, then T4,
then T2 again), the rooms in the middle lose both `prev` and `next` and become
free again; the swap still happens at the two ends of the cancelled stretch.

---

## 6. Rebuilding the paths from `next`

After each `augment`, `collectPaths` turns `prev`/`next`/`direct` back into
`path` structs.

A path starts at every neighbour `w` of the start whose predecessor is the
start:

```c
    // every neighbour of src whose prev is src starts a path
    while (ok && (w = ALnext(adj, src, &i)) != -1)
    {
        if (w != sink && prev[w] == src) ok = addPath(paths, buildPath(src, sink, w, next));
    }
```
*(src/solver.c:collectPaths)*

From that first room, `buildPath` just follows `next` until it meets the end.
It walks once to count the rooms and once to copy them:

```c
    for (int v = first; v != sink; v = next[v]) len++;
    p = Pnew(len);
    if (!p) return NULL;
    p->nodes[0] = src;
    len         = 1;
    for (int v = first; v != sink; v = next[v]) p->nodes[len++] = v;
    p->nodes[len] = sink;
```
*(src/solver.c:buildPath)*

On `ex_3` after the second `augment`, the neighbours of 0 are 1 and 3, and
both have `prev == 0`:

- from 1: `next[1] = 5`, `next[5] = 6`, `next[6] = 7` gives `0-1-5-6-7`;
- from 3: `next[3] = 4`, `next[4] = 2`, `next[2] = 7` gives `0-3-4-2-7`.

If `direct` is set, a two-room path `start, end` is added as well. `addPath`
inserts each path so that the list stays **sorted by increasing length**; on
equal lengths the new one goes after the existing ones:

```c
    while (*paths && ((path*) (*paths)->content)->len <= p->len) paths = &(*paths)->next;
    n->next = *paths;
    *paths  = n;
```
*(src/solver.c:addPath)*

The sorting matters: `pathsTurns` and `quotas` both rely on meeting the
shortest paths first.

---

## 7. Choosing the best set of paths for K ants

### The main loop

```c
    while (bfs(adj, V, src, sink, prev, next, direct, parent))
    {
        int turns;

        augment(parent, src, sink, prev, next, &direct);
        if (!collectPaths(adj, src, sink, next, prev, direct, &set))
        {
            ...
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
```
*(src/solver.c:pathFinder)*

Each successful search adds one path to the flow. The resulting set is rebuilt,
scored with `pathsTurns`, and kept only if it is **strictly** better than the
best so far. On a tie the earlier set, which has fewer paths, stays. The loop
runs until no more path can be added: it does not stop early, because a set
with more paths can be worse first and better later.

### How many turns does one path need?

Take one path with `L` tunnels. One ant can enter it per turn. The ant that
enters on turn 1 needs `L` moves, so it arrives at the end of turn `L`. The
ant that enters on turn 2 arrives on turn `L + 1`, and so on: one arrival per
turn from turn `L` onwards. So within `T` turns, the path delivers

```
T - L + 1   ants      (when T >= L, otherwise 0)
```

Check with `L = 3`, `T = 5`: arrivals on turns 3, 4, 5, that is 3 ants, and
`5 - 3 + 1 = 3`.

### Several paths

Use the `j` shortest paths, with lengths `L1 <= L2 <= ... <= Lj`, and call
`sum = L1 + ... + Lj`. In `T` turns together they deliver

```
(T - L1 + 1) + ... + (T - Lj + 1)  =  j * T - sum + j
```

We want the smallest `T` for which this is at least `ants`:

```
j * T - sum + j >= ants
j * T           >= ants + sum - j
T               >= (ants + sum) / j - 1
T                = ceil((ants + sum) / j) - 1
```

In C, `ceil(x / j)` on positive ints is written `(x + j - 1) / j`, which gives
the line in the code:

```c
        if (L == 1) return 1;
        sum += L;
        j++;
        t = (ants + sum + j - 1) / j - 1;
        if (t < L) break;
        if (best == -1 || t < best) best = t;
```
*(src/solver.c:pathsTurns)*

The loop adds the paths one at a time, shortest first, and computes `t` for
"the `j` shortest paths". Two details:

- **`if (t < L) break;`** The formula assumed every path delivers
  `T - L + 1` ants, which is only true when `T >= L`. If the computed `t` is
  smaller than the length of the path just added, that path cannot deliver
  even one ant in time, the formula is no longer valid, and since the
  remaining paths are longer still, the loop stops. The best `t` seen so far
  is the answer.
- **`if (L == 1) return 1;`** A path with one tunnel is the direct start-end
  tunnel. It has no intermediate room, so no one-ant-per-room limit: all ants
  cross in the same turn.

`L` is `((path*) paths->content)->len - 1`: rooms minus one, the number of
tunnels.

### Worked example: `ex_4` with 5 ants (run)

After the first `augment`, the set is `{0-1-2-5}` (`L = 3`):

```
j = 1: sum = 3, t = (5 + 3 + 1 - 1) / 1 - 1 = 7      7 >= 3, best = 7
```

After the second `augment`, the set is `{0-6-7-2-5 (L = 4), 0-1-3-4-8-5 (L = 5)}`:

```
j = 1: sum = 4, t = (5 + 4 + 1 - 1) / 1 - 1 = 8      8 >= 4, best = 8
j = 2: sum = 9, t = (5 + 9 + 2 - 1) / 2 - 1 = 15 / 2 - 1 = 7 - 1 = 6
                                                     6 >= 5, best = 6
```

The program reports the same scores (7, then 6), so `6 < 7` and the two-path
set replaces the single path.

Same graph with **1 ant** (**run**: scores 3, then 4). For the two-path set:

```
j = 1: sum = 4, t = (1 + 4) / 1 - 1 = 4              4 >= 4, best = 4
j = 2: sum = 9, t = (1 + 9 + 1) / 2 - 1 = 5 - 1 = 4  4 < 5: break
```

The second path (5 tunnels) cannot deliver anything in 4 turns, so the loop
stops; the set scores 4, worse than the single short path (3), and the single
path is kept.

### Where the switch happens

One-path set: `L = 3` on both graphs, so `turns = ants + 2`. Two-path set:
`ex_3` has lengths 4 and 4, `ex_4` has lengths 4 and 5. The "selected" column
and its turn count were checked by running the program for each ant count;
the score of the set that was *not* selected is computed from the formula
(except `ex_3` with 3 ants and `ex_4` with 1 and 5 ants, where both scores
were printed by an instrumented run).

`ex_3`:

| ants | 1 path `0-1-2-7` | 2 paths | selected |
|---|---|---|---|
| 1 | 3 | 4 | 1 path |
| 2 | 4 | 4 | 1 path (tie) |
| 3 | 5 | 5 | 1 path (tie) |
| 4 | 6 | **5** | **2 paths** |
| 5 | 7 | 6 | 2 paths |
| 6 | 8 | 6 | 2 paths |
| 7 | 9 | 7 | 2 paths |
| 8 | 10 | 7 | 2 paths |

`ex_4`:

| ants | 1 path `0-1-2-5` | 2 paths | selected |
|---|---|---|---|
| 1 | 3 | 4 | 1 path |
| 2 | 4 | 5 | 1 path |
| 3 | 5 | 5 | 1 path (tie) |
| 4 | 6 | 6 | 1 path (tie) |
| 5 | 7 | **6** | **2 paths** |
| 6 | 8 | 7 | 2 paths |
| 7 | 9 | 7 | 2 paths |
| 8 | 10 | 8 | 2 paths |

The switch is at **4 ants on `ex_3`** and at **5 ants on `ex_4`**. The `ex_4`
row values agree with the comment above `ex_4` in `src/main.c` ("1 ant: 3
turns vs 4, 2 ants: 4 vs 5, 3-4 ants: equal, 5 ants: 7 vs 6").

---

## 8. Distributing and moving the ants

`pathRunner` receives the selected set and prints the moves. It recomputes
`turns` with `pathsTurns`, then decides how many ants each path receives.

### Quotas

```c
        // direct tunnel: no room in between, no limit per turn
        if (L == 1) q[k] = ants;
        else if (turns - L + 1 <= 0) q[k] = 0;
        else if (turns - L + 1 < ants) q[k] = turns - L + 1;
        else q[k] = ants;
        ants -= q[k];
```
*(src/solver.c:quotas)*

Paths are taken from the shortest. Each one receives as many ants as it can
deliver within `turns` turns, which is the `turns - L + 1` of section 7, but
never more than the ants still unassigned (`ants` is decreased as the loop
goes). A path too long to deliver anything gets 0.

`ex_4`, 5 ants, `turns = 6`: the path with `L = 4` gets `6 - 4 + 1 = 3`, the
path with `L = 5` gets `6 - 5 + 1 = 2`, total 5. `ex_3`, 4 ants, `turns = 5`:
each path (`L = 4`) gets `5 - 4 + 1 = 2`.

### One turn

```c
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
```
*(src/solver.c:pathRunner)*

Each iteration of the `while` is one turn and prints one line. For every path
it first moves the ants already on the path, then lets a new ant in. `ends`
counts the ants that have reached the end; the loop stops when all have.

**`advance`** moves every ant of a path one room forward:

```c
    for (int i = p->len - 2; i > 0; i--)
    {
        int ant = p->nodes[i + p->len];

        if (!ant) continue;
        printf("L%d-%d ", ant, p->nodes[i + 1]);
        p->nodes[i + p->len] = 0;
        if (i + 1 == p->len - 1) ends++;
        else p->nodes[i + 1 + p->len] = ant;
    }
```
*(src/solver.c:advance)*

`i` goes over the intermediate rooms **from the last one back to the first**.
This order matters: the ant closest to the end moves first and frees its room
before the ant behind it steps in, so no ant slot is ever overwritten.
`p->nodes[i + p->len]` is the ant slot of room `i` (second half of the array,
section 3). If the room ahead is the end (`i + 1 == p->len - 1`), the ant is
counted as arrived and is not stored anywhere.

**`dispatchAnts`** lets the next ant enter the path:

```c
    if (*quota <= 0) return 0;
    printf("L%d-%d ", *ant_id, p->nodes[1]);
    p->nodes[p->len + 1] = (*ant_id)++;
    (*quota)--;
    return 0;
```
*(src/solver.c:dispatchAnts)*

If the path still has quota, the ant with the next id moves into the first
room after the start (`p->nodes[1]`, ant slot `p->len + 1`). Since `advance`
ran just before, that room is empty. Ant ids are handed out in dispatch order,
so within a turn they alternate between paths.

### Real output: `ex_3` with 4 ants (run)

```
paths:
path (len 3): [0]-[1]-[5]-[6]-[7]
path (len 3): [0]-[3]-[4]-[2]-[7]

ants: 4
turns: 5

L1-1 L2-3 
L1-5 L3-1 L2-4 L4-3 
L1-6 L3-5 L2-2 L4-4 
L1-7 L3-6 L2-7 L4-2 
L3-7 L4-7 
```

Ants 1 and 3 use the first path, ants 2 and 4 the second. Five lines, five
turns, as computed. With the default `g_ants = 3` the program selects the
single path instead and also takes 5 turns (**run**):

```
L1-1 
L1-2 L2-1 
L1-7 L2-2 L3-1 
L2-7 L3-2 
L3-7 
```

### The direct start-end tunnel

When start and end are neighbours, the walk found by the BFS is just
(start, out) -> (end, in). `augment` sets `direct = 1`, `hasFlow` then reports
that tunnel as used so the next search ignores it, and `collectPaths` adds the
two-room path. In the runner, that path gets a special treatment:

```c
    if (p->len == 2)
    {
        for (; *quota > 0; (*quota)--, ends++) printf("L%d-%d ", (*ant_id)++, p->nodes[1]);
        return ends;
    }
```
*(src/solver.c:dispatchAnts)*

All its ants cross in the same turn. Because the direct path is the shortest,
it is first in the list, `quotas` gives it every ant, and `pathsTurns` returns
1. Any set containing it scores 1, so the first such set is kept.

This case is not among `ex_1` .. `ex_4`. It was tested on a temporary copy of
the sources with an extra graph (4 rooms, tunnels 0-3, 0-1, 1-2, 2-3, start 0,
end 3) and 3 ants (**run**): the search terminates, two sets are scored 1
each, the first (direct tunnel only) is kept, and the output is

```
path (len 0): [0]-[3]

ants: 3
turns: 1

L1-3 L2-3 L3-3 
```

---

## 9. Complexity

Notation: `V` rooms, `E` tunnels, `F` = maximum number of disjoint paths
(at most the smaller of the number of neighbours of start and of end).

### Time

- **One search (`bfs`)**: resetting `parent` costs `2 * V`. Each state enters
  the queue at most once (`visit` refuses reached states). An `in` state does
  constant work; an `out` state scans the neighbours of its room once. Total:
  `O(V + E)`.
- **Number of searches**: each success adds one path, so there are `F`
  successful searches and one final failed one.
- **After each success**: `augment` walks the chain twice (`O(V)`),
  `collectPaths` follows every path twice (`O(V)` in total, since paths share
  no room) and inserts each into a sorted list (`O(F)` per insertion, so
  `O(F * F)` per rebuild), `pathsTurns` is `O(F)`.
- **Whole `pathFinder`**: `O(F * (V + E))` for the searches, plus `O(F^3)` at
  worst for the repeated sorted insertions. `F` is small in practice.
- **`pathRunner`**: each turn visits every room of every selected path, so
  `O(turns * V)`, which is also the order of the output size.

Building the adjacency list in `main` costs `O(V * V)` because `calloc` clears
`V * V` ints.

### Memory

| what | size |
|---|---|
| `adjlist` | `V * V` ints |
| `prev`, `next` | `V` ints each |
| `parent` | `2 * V` ints |
| queue | at most `2 * V` ints in use (capacity starts at 50 and doubles) |
| paths | `2 * len` ints per path; two sets alive at most (best and candidate) |

The adjacency list dominates everything. With 4-byte ints, 1 000 rooms take
4 MB and 10 000 rooms take 400 MB, whatever the number of tunnels.

---

## 10. Known limitations and oddities

These were noticed while documenting; nothing was changed.

**About the algorithm**

- **Best among the sets produced, not a proven optimum.** `pathFinder`
  compares only the sets it meets: the set after 1 augmentation, after 2, and
  so on. For a given number of paths `j` there may exist another set of `j`
  disjoint paths with a smaller total length, and the code never looks for it.
  The BFS minimises the number of steps of each *walk*, counting a cancel step
  as one more step, which is not the same as minimising the total length of
  the resulting *set* (that would need a min-cost flow, where a cancel step
  counts as a negative length). The result is always a valid solution, but optimality in general is not guaranteed. (No
  failing map was searched for or found while writing this document.)
- **The adjacency list is `V * V` ints** (section 9): large maps from the
  generator will use a lot of memory for mostly empty rows.
- **A row can still overflow, in one case.** Row `i` has room for a count
  and `n - 1` neighbours. `ALadd` refuses duplicates, but it only checks
  `node_id`, not `adjacent` or the count, and it accepts a room linked to
  itself. A room linked to itself *and* to every other room has `n`
  neighbours, one more than its row holds, and the last one is written into
  the next row.
- **Allocation failures in the search are silent.** `visit` ignores the
  return value of `Qpush`: if the queue cannot grow, the state is marked
  reached but never explored. Likewise, if `Qinit` fails, `bfs` returns
  `false`, which `pathFinder` reads as "no more path". In both cases the
  solver may return fewer paths without reporting an error.

**Inconsistencies between code, comments and docs**

- **Three meanings of "length"**: `path.len` counts rooms, `L` in
  `pathsTurns`/`quotas` counts tunnels (`len - 1`), and `Pprint` prints
  `len - 2` as "len" (so the direct path prints `len 0` and `0-1-2-7` prints
  `len 2`).
- **`CLAUDE.md` is out of date** for the solver: it mentions a residual
  matrix in `graph.c` used by the solver, a debug cap `kaboum` and an infinite
  loop when start is directly linked to end. In the current code `graph.c` is
  not used by `bfs.c`/`solver.c` (the flow lives in `prev`/`next`/`direct`),
  there is no `kaboum`, and the direct case terminates (section 8). The
  "warning at top of `main.c`" it refers to is not there either. `main.c`
  also defines `ex_4`, not only `ex_1` .. `ex_3`.
- **`note.md`** describes the residual-matrix formulation
  (`residual[u][v]`), not the `prev`/`next` formulation actually implemented.
- **Comment in `bfs`**: `// room = q / 2     (old state)` and
  `// side = q % 2` use `q`, which is the queue in that function; the
  variable they describe is `s`.
- **`Qsize` and `test_queue`** are defined in `src/queue.c` but not declared
  in `include/queue.h`.
- **Output format**: `main` and `pathRunner` print debugging information
  (tunnel list, adjacency list, `paths:`, `ants:`, `turns:`), each move is
  followed by a trailing space, and rooms are printed as integer ids. The
  parsing half is not connected yet (the real `main` is commented out), so
  this is not yet the output the subject asks for.

---

## 11. How the traces were checked

The binary was built outside the worktree with
`gcc -Wall -Wextra -Iinclude -Ilibft src/*.c -L<lem_in>/libft -lft` (no
warnings; `libft.a` was present) and run unmodified: this gives the default
output for `ex_3` with 3 ants.

For everything else, a temporary copy of `src/` was edited (never the
worktree) to select the example and the ant count from the environment, to add
a direct-tunnel test graph, and to print each popped state, each `visit`, the
queue, `parent`, `prev`, `next`, `direct`, and the score of each candidate
set.

| item | how |
|---|---|
| BFS traces, searches 1, 2 and 3 on `ex_3` (states, queue, `parent`) | run |
| `prev` / `next` before and after the second `augment` on `ex_3` | run |
| per-step table of `augment` (which line writes what) | read, consistent with the arrays from the run |
| rebuilt paths on `ex_3` and `ex_4` | run |
| selected set and turn count, `ex_3` and `ex_4`, ants 1 to 8 | run |
| score of both sets: `ex_3` 3 ants; `ex_4` 1 and 5 ants | run |
| score of the non-selected set for the other ant counts | computed from the formula in `pathsTurns` |
| move lines for `ex_3` with 3 and 4 ants | run |
| direct start-end tunnel behaviour and output | run, on an extra graph not in the repository |
| greedy failure on `ex_3` | read (the greedy BFS is no longer in the source) |
| complexity figures | read |
| `ALadd` timings (section 12) | run, with a throwaway benchmark built with `-O2`, not in the repository |

---

## 12. Making the adjacency list faster

### What adding a tunnel costs now

Before appending, `ALadd` calls `ALhas`, which scans the row of `node_id`
with `ALnext` to refuse a duplicate. Only that one row is scanned, not the
whole list. Adding the k-th neighbour of a room compares against the `k - 1`
already there, so a room that ends with `d` neighbours costs about `d² / 2`
comparisons in total, and building the whole list costs the sum of that over
all rooms.

On a typical lem-in map a room has between 2 and 10 tunnels, which is a few
dozen comparisons per room. The worst case is a hub, a room linked to
(almost) every other room, where `d` is close to `n`. Measured on a
5000-room star (room 0 linked to all the others):

| what | time |
|---|---|
| adding all 9998 entries (row 0 grows to 4999 neighbours) | 32.5 ms |
| adding the same links again, all refused as duplicates | 12.6 ms |

The second line is the scan alone: about 12.5 million comparisons, roughly
1 ns each. The first line also pays for the first touches of the memory
`calloc` returned.

### The real limit is the `n * n` block

The scan is not what stops large maps. `ALnew` gives every room a row of `n`
ints, whatever its number of tunnels (section 9): 100 MB for 5000 rooms,
1.6 GB for 20 000. Above 46340 rooms `n * n` overflows an `int`.

### Options, if it ever matters

1. **Remove duplicates once, after loading.** `ALadd` goes back to a plain
   append. After the last tunnel, sort each row and drop repeated
   neighbours: `O(E log d)` in total instead of `O(d²)` per room. This keeps
   the current layout, so it does not help with memory.
2. **A bit matrix for "already linked?".** `n * n` bits answer the question
   in constant time: 3 MB for 5000 rooms. It grows as `n²` too, so it makes
   the memory problem worse, only more slowly than the int block.
3. **Rows sized to the real number of neighbours.** Either each room owns an
   array that doubles when full (like the queue), or, since the parser reads
   every tunnel before the solver starts, one block of `2 * E` ints with an
   offset per room (count the neighbours of each room first, then fill).
   Memory drops to `O(V + E)`, the `n * n` overflow disappears, and the
   duplicate scan
   stays short because a row only holds real neighbours. `ALnext` and
   `ALcount` keep their interface, so `bfs` and `pathFinder` do not change.
   This is the most work, but it is the only option that fixes the limit
   above.

The scan is kept for now: it is simple, and fast enough for the maps
lem-in deals with. Option 3 is the one to pick once maps grow past a few
thousand rooms.
