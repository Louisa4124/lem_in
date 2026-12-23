#!/usr/bin/env python3
"""Independent checker for lem_in output (shares no code with the solver).

As a module: used by tools/run_all.py.
As a script:  ./lem_in big_grid_100 10 | python3 tools/check.py big_grid_100 10

Checks, for one map and one run:
  - the map itself (ids, self-loops, duplicates, E, connectivity);
  - every printed path goes src -> sink along real tunnels;
  - paths share no room except src and sink;
  - path count == max number of vertex-disjoint paths (own Dinic max-flow on
    the node-split graph);
  - ant moves: ids in 1..N, at most one move per ant per turn, each move
    along a tunnel from the ant's current room, at most one ant per
    intermediate room at the end of each turn, every ant ends in the sink.
"""
import re
import sys
from collections import deque

MAP_RE = re.compile(r"\bmap\s+(\w+)\s*=\s*\{(.*?)\n\};", re.S)
PAIR_RE = re.compile(r"\{\s*(\d+)\s*,\s*(\d+)\s*\}")


def parse_maps(*c_files):
    """Read every `map name = {...};` initialiser of the given C files."""
    maps = {}
    for path in c_files:
        with open(path) as f:
            text = f.read()
        for name, body in MAP_RE.findall(text):
            def field(k):
                return int(re.search(r"\.%s\s*=\s*(\d+)" % k, body).group(1))
            links = body[body.index(".links"):]
            maps[name] = {
                "name": name,
                "V": field("V"),
                "E": field("E"),
                "src": field("src"),
                "sink": field("sink"),
                "edges": [(int(a), int(b)) for a, b in PAIR_RE.findall(links)],
            }
    return maps


def validate_map(m):
    """Return a list of problems with the map definition itself."""
    errs = []
    V, edges = m["V"], m["edges"]
    if len(edges) != m["E"]:
        errs.append(f"E={m['E']} but {len(edges)} tunnels listed")
    seen = set()
    used = set()
    for a, b in edges:
        if not (0 <= a < V and 0 <= b < V):
            errs.append(f"tunnel {a}-{b} out of range (V={V})")
        if a == b:
            errs.append(f"self-loop on {a}")
        e = (min(a, b), max(a, b))
        if e in seen:
            errs.append(f"duplicate tunnel {a}-{b}")
        seen.add(e)
        used.update(e)
    if used and max(used) + 1 != V:
        errs.append(f"V={V} but highest room id is {max(used)}")
    if not (0 <= m["src"] < V and 0 <= m["sink"] < V):
        errs.append("src/sink out of range")
    return errs


def adjacency(m):
    adj = {}
    for a, b in m["edges"]:
        adj.setdefault(a, set()).add(b)
        adj.setdefault(b, set()).add(a)
    return adj


def max_disjoint(m):
    """Max number of vertex-disjoint src->sink paths (Dinic, node split)."""
    V, src, sink = m["V"], m["src"], m["sink"]
    INF = 1 << 30
    head = [[] for _ in range(2 * V)]  # v_in = 2v, v_out = 2v + 1
    to, cap = [], []

    def arc(u, v, c):
        head[u].append(len(to)); to.append(v); cap.append(c)
        head[v].append(len(to)); to.append(u); cap.append(0)

    for v in range(V):
        arc(2 * v, 2 * v + 1, INF if v in (src, sink) else 1)
    for a, b in set((min(a, b), max(a, b)) for a, b in m["edges"]):
        if a == b:
            continue
        arc(2 * a + 1, 2 * b, 1)
        arc(2 * b + 1, 2 * a, 1)
    s, t = 2 * src, 2 * sink + 1
    flow = 0
    while True:
        level = [-1] * (2 * V)
        level[s] = 0
        q = deque([s])
        while q:
            u = q.popleft()
            for e in head[u]:
                if cap[e] > 0 and level[to[e]] < 0:
                    level[to[e]] = level[u] + 1
                    q.append(to[e])
        if level[t] < 0:
            return flow
        it = [0] * (2 * V)
        while True:
            # iterative dfs for one augmenting path in the level graph
            stack, u = [], s
            while u != t:
                if it[u] < len(head[u]):
                    e = head[u][it[u]]
                    if cap[e] > 0 and level[to[e]] == level[u] + 1:
                        stack.append(e)
                        u = to[e]
                    else:
                        it[u] += 1
                elif stack:
                    e = stack.pop()
                    u = to[e ^ 1]
                    it[u] += 1
                else:
                    break
            if u != t:
                break
            push = min(cap[e] for e in stack)
            for e in stack:
                cap[e] -= push
                cap[e ^ 1] += push
            flow += push


PATH_RE = re.compile(r"^path \(len -?\d+\): (.*)$")
MOVE_RE = re.compile(r"^L(-?\d+)-(-?\d+)$")


def parse_output(text):
    """Split lem_in stdout into (paths, turns, no_path, problems)."""
    paths, turns, errs = [], [], []
    no_path = False
    in_moves = False
    lines = text.split("\n")
    i = 0
    while i < len(lines):
        line = lines[i]
        i += 1
        if not in_moves:
            mo = PATH_RE.match(line)
            if mo:
                rooms = re.findall(r"\[(-?\d+)[^\]]*\]", mo.group(1))
                paths.append([int(r) for r in rooms])
            elif line.startswith("no path found"):
                no_path = True
            elif line.startswith("ants: "):
                in_moves = True
                if i < len(lines) and lines[i] == "":
                    i += 1  # blank line after the header
            continue
        turns.append(line)
    # the runner ends with one blank line; split adds one more empty item
    while turns and turns[-1] == "":
        turns.pop()
    parsed = []
    for n, line in enumerate(turns, 1):
        moves = []
        for tok in line.split():
            mo = MOVE_RE.match(tok)
            if not mo:
                errs.append(f"turn {n}: bad token {tok!r}")
                continue
            moves.append((int(mo.group(1)), int(mo.group(2))))
        if not moves:
            errs.append(f"turn {n}: no move")
        parsed.append(moves)
    return paths, parsed, no_path, errs


def check_paths(m, paths, adj):
    errs = []
    src, sink = m["src"], m["sink"]
    used = {}
    for n, p in enumerate(paths):
        if len(p) < 2 or p[0] != src or p[-1] != sink:
            errs.append(f"path {n}: does not go src->sink: {p[:6]}...")
            continue
        for a, b in zip(p, p[1:]):
            if b not in adj.get(a, ()):
                errs.append(f"path {n}: no tunnel {a}-{b}")
        for r in p[1:-1]:
            if r in (src, sink):
                errs.append(f"path {n}: passes through src/sink")
            elif r in used:
                errs.append(f"path {n}: room {r} shared with path {used[r]}")
            used[r] = n
    if sum(1 for p in paths if len(p) == 2) > 1:
        errs.append("direct src-sink tunnel used by more than one path")
    return errs


def check_moves(m, turns, ants, adj, max_errs=10):
    errs = []
    src, sink = m["src"], m["sink"]
    pos = {a: src for a in range(1, ants + 1)}
    occupied = {}  # intermediate room -> ant
    for n, moves in enumerate(turns, 1):
        moved = set()
        for ant, room in moves:
            if ant not in pos:
                errs.append(f"turn {n}: unknown ant L{ant}")
                continue
            if ant in moved:
                errs.append(f"turn {n}: L{ant} moves twice")
            moved.add(ant)
            cur = pos[ant]
            if cur == sink:
                errs.append(f"turn {n}: L{ant} moves after reaching sink")
            if room not in adj.get(cur, ()):
                errs.append(f"turn {n}: L{ant} {cur}->{room} is not a tunnel")
            if occupied.get(cur) == ant:
                del occupied[cur]
            pos[ant] = room
        # occupancy is checked at the end of the turn
        here = {}
        for ant in moved:
            r = pos[ant]
            if r in (src, sink):
                continue
            if r in here or (r in occupied and occupied[r] != ant):
                other = here.get(r, occupied.get(r))
                errs.append(f"turn {n}: room {r} holds L{other} and L{ant}")
            here[r] = ant
        occupied.update(here)
        if len(errs) >= max_errs:
            errs.append("... (stopping after too many errors)")
            return errs
    left = [a for a, r in pos.items() if r != sink]
    if left:
        errs.append(f"{len(left)} ant(s) not in sink at the end, "
                    f"first: L{left[0]} in room {pos[left[0]]}")
    return errs


def check_run(m, text, ants, expected=None, adj=None):
    """Full check of one run. Returns a dict with counts and error lists."""
    adj = adj if adj is not None else adjacency(m)
    expected = expected if expected is not None else max_disjoint(m)
    paths, turns, no_path, perr = parse_output(text)
    path_errs = check_paths(m, paths, adj)
    if len(paths) != expected:
        path_errs.append(f"{len(paths)} path(s) found, max is {expected}")
    if no_path and paths:
        path_errs.append("'no path found' printed together with paths")
    move_errs = perr + check_moves(m, turns, ants, adj) if paths else perr
    if not paths and expected:
        move_errs.append("no moves to check")
    return {
        "paths": len(paths),
        "expected": expected,
        "turns": len(turns),
        "path_errs": path_errs,
        "move_errs": move_errs,
    }


def main():
    if len(sys.argv) < 3:
        sys.exit("usage: lem_in MAP ANTS | check.py MAP ANTS [c files...]")
    files = sys.argv[3:] or ["src/main.c", "src/maps_big.c"]
    m = parse_maps(*files)[sys.argv[1]]
    res = check_run(m, sys.stdin.read(), int(sys.argv[2]))
    errs = validate_map(m) + res["path_errs"] + res["move_errs"]
    print(f"{m['name']}: V={m['V']} E={m['E']} paths={res['paths']} "
          f"max={res['expected']} turns={res['turns']} "
          f"{'FAIL' if errs else 'OK'}")
    for e in errs:
        print("  " + e)
    sys.exit(1 if errs else 0)


if __name__ == "__main__":
    main()
