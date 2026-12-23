#!/usr/bin/env python3
"""Generate big test graphs for lem_in as C `map` structs.

Usage:  python3 tools/gen_maps.py [-o src/maps_big.c] [--seed N]
                                  [--sizes 10,20] [--shapes sparse,grid]
                                  [--count N]

Deterministic: the same seed always gives the same file. Every map is
validated before being written (ids in 0..V-1, no self-loop, no duplicate
tunnel, src and sink connected), so a bad generator fails here and not in C.

Shapes (one of each per size):
  sparse      random connected graph, average degree ~3.5
  dense       random connected graph, average degree ~8 (many paths that
              cross each other: lots of flow cancellation)
  corridors   k disjoint corridors src->sink plus random cross links
  grid        w x h lattice, src/sink in the middle of opposite sides
  bottleneck  two random blobs joined by one chain of rooms (max flow 1)
  hub         high-degree src and sink, 4 random layers in between

Room ids are shuffled, so src/sink are not always 0 and V-1.
"""
import argparse
import random
import sys
import zlib

SIZES = [10, 20, 50, 100, 200, 500, 1000, 2000, 5000]
SHAPES = ["sparse", "dense", "corridors", "grid", "bottleneck", "hub"]


class Builder:
    def __init__(self, rng):
        self.rng = rng
        self.n = 0
        self.edges = set()

    def room(self):
        self.n += 1
        return self.n - 1

    def rooms(self, k):
        return [self.room() for _ in range(k)]

    def link(self, a, b):
        """Add tunnel a-b. Return False for a self-loop or a duplicate."""
        if a == b:
            return False
        e = (a, b) if a < b else (b, a)
        if e in self.edges:
            return False
        self.edges.add(e)
        return True

    def blob(self, nodes, avg_degree=3.5):
        """Random connected graph on `nodes`: random tree + extra tunnels."""
        rng = self.rng
        for i in range(1, len(nodes)):
            self.link(nodes[i], nodes[rng.randrange(i)])
        n = len(nodes)
        want = min(int(round(avg_degree * n / 2)), n * (n - 1) // 2)
        have = n - 1
        tries = 0
        while have < want and tries < 50 * want:
            tries += 1
            if self.link(rng.choice(nodes), rng.choice(nodes)):
                have += 1


def gen_sparse(b, n):
    nodes = b.rooms(n)
    b.blob(nodes)
    return nodes[0], nodes[-1]


def gen_dense(b, n):
    nodes = b.rooms(n)
    b.blob(nodes, 8)
    return nodes[0], nodes[-1]


def gen_corridors(b, n):
    rng = b.rng
    k = max(2, int(round(n ** 0.5 / 1.5)))
    src, sink = b.room(), b.room()
    inner = n - 2
    cors = []
    for i in range(k):
        length = inner // k + (1 if i < inner % k else 0)
        c = b.rooms(length)
        cors.append(c)
        b.link(src, c[0])
        for x, y in zip(c, c[1:]):
            b.link(x, y)
        b.link(c[-1], sink)
    want = max(1, n // 3)
    done = tries = 0
    while done < want and tries < 50 * want:
        tries += 1
        i, j = rng.sample(range(k), 2)
        if b.link(rng.choice(cors[i]), rng.choice(cors[j])):
            done += 1
    return src, sink


def gen_grid(b, n):
    w = max(2, int(n ** 0.5))
    h = max(2, n // w)
    cell = [[b.room() for _ in range(w)] for _ in range(h)]
    for y in range(h):
        for x in range(w):
            if x + 1 < w:
                b.link(cell[y][x], cell[y][x + 1])
            if y + 1 < h:
                b.link(cell[y][x], cell[y + 1][x])
    return cell[h // 2][0], cell[h // 2][w - 1]


def gen_bottleneck(b, n):
    rng = b.rng
    chain_len = max(1, n // 5)
    na = (n - chain_len) // 2
    nb = n - chain_len - na
    A, B = b.rooms(na), b.rooms(nb)
    b.blob(A)
    b.blob(B)
    chain = b.rooms(chain_len)
    for x, y in zip(chain, chain[1:]):
        b.link(x, y)
    src, sink = A[0], B[0]
    # attach the chain away from src/sink when the blob is big enough
    b.link(rng.choice(A[1:] or A), chain[0])
    b.link(chain[-1], rng.choice(B[1:] or B))
    return src, sink


def gen_hub(b, n):
    rng = b.rng
    src, sink = b.room(), b.room()
    inner = n - 2
    layers = []
    for i in range(4):
        layers.append(b.rooms(inner // 4 + (1 if i < inner % 4 else 0)))
    layers = [l for l in layers if l]
    for v in layers[0]:
        b.link(src, v)
    for v in layers[-1]:
        b.link(v, sink)
    for cur, nxt in zip(layers, layers[1:]):
        b.link(cur[0], nxt[0])  # guarantees src-sink connectivity
        for v in cur:
            for _ in range(2):
                b.link(v, rng.choice(nxt))
    return src, sink


GENS = {
    "sparse": gen_sparse,
    "dense": gen_dense,
    "corridors": gen_corridors,
    "grid": gen_grid,
    "bottleneck": gen_bottleneck,
    "hub": gen_hub,
}

# Hand-written regression maps: (name, V, src, sink, tunnels, comment).
# Minimal reproducers for bugs found with the generated maps go here.
REGRESSIONS = [
    ("rep_direct", 2, 0, 1, [(0, 1)],
     "direct src-sink tunnel only: 2-room path in the runner"),
    ("rep_direct_plus", 3, 0, 2, [(0, 2), (0, 1), (1, 2)],
     "direct src-sink tunnel plus one path through a room"),
    ("rep_direct_cancel", 8, 0, 7,
     [(0, 1), (0, 3), (1, 2), (1, 5), (2, 4), (2, 7), (3, 4), (5, 6),
      (6, 7), (0, 7)],
     "ex_3 (needs a flow cancellation) plus a direct src-sink tunnel"),
]


def validate(name, V, src, sink, edges):
    seen = set()
    adj = [[] for _ in range(V)]
    assert 0 <= src < V and 0 <= sink < V and src != sink, name
    for a, b in edges:
        assert 0 <= a < V and 0 <= b < V, (name, a, b)
        assert a != b, (name, "self-loop", a)
        e = (min(a, b), max(a, b))
        assert e not in seen, (name, "duplicate", e)
        seen.add(e)
        adj[a].append(b)
        adj[b].append(a)
    assert all(adj[v] for v in range(V)), (name, "isolated room")
    stack, reach = [src], {src}
    while stack:
        for w in adj[stack.pop()]:
            if w not in reach:
                reach.add(w)
                stack.append(w)
    assert sink in reach, (name, "src and sink not connected")


def make(shape, size, seed):
    rng = random.Random(zlib.crc32(f"{seed}:{shape}:{size}".encode()))
    b = Builder(rng)
    src, sink = GENS[shape](b, size)
    # shuffle room ids, tunnel order and tunnel direction
    perm = list(range(b.n))
    rng.shuffle(perm)
    edges = [(perm[x], perm[y]) for x, y in sorted(b.edges)]
    edges = [(y, x) if rng.random() < 0.5 else (x, y) for x, y in edges]
    rng.shuffle(edges)
    return b.n, perm[src], perm[sink], edges


def emit(out, name, V, src, sink, edges, comment):
    out.write(f"/* {comment} */\n")
    out.write(f"static map {name} = {{\n")
    out.write(f"    .V = {V}, .E = {len(edges)}, .src = {src}, "
              f".sink = {sink},\n")
    out.write("    .links = {\n")
    for i in range(0, len(edges), 8):
        row = ", ".join(f"{{{a}, {b}}}" for a, b in edges[i:i + 8])
        out.write(f"        {row},\n")
    out.write("    }\n};\n\n")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-o", "--output", default="src/maps_big.c")
    ap.add_argument("--seed", type=int, default=42)
    ap.add_argument("--sizes", default=",".join(map(str, SIZES)))
    ap.add_argument("--shapes", default=",".join(SHAPES))
    ap.add_argument("--count", type=int, default=1,
                    help="maps per size and shape (seeds seed..seed+count-1,"
                    " names get a _s<seed> suffix when count > 1)")
    args = ap.parse_args()

    maps = []
    for size in [int(x) for x in args.sizes.split(",")]:
        for shape in args.shapes.split(","):
            for seed in range(args.seed, args.seed + args.count):
                V, src, sink, edges = make(shape, size, seed)
                suffix = f"_s{seed}" if args.count > 1 else ""
                maps.append((f"big_{shape}_{size}{suffix}", V, src, sink,
                             edges, f"{shape}, nominal size {size}, "
                             f"seed {seed}"))
    for name, V, src, sink, edges, comment in REGRESSIONS:
        maps.append((name, V, src, sink, edges, comment))
    for name, V, src, sink, edges, _ in maps:
        validate(name, V, src, sink, edges)

    with open(args.output, "w") as out:
        out.write("// Generated by tools/gen_maps.py --seed "
                  f"{args.seed}. Do not edit.\n")
        out.write("// clang-format off\n")
        out.write('#include "map.h"\n\n')
        for m in maps:
            emit(out, *m)
        out.write("map_entry g_big_maps[] = {\n")
        for m in maps:
            out.write(f'    {{"{m[0]}", &{m[0]}}},\n')
        out.write("};\n\n")
        out.write(f"const int g_big_maps_len = {len(maps)};\n")
    print(f"{args.output}: {len(maps)} maps, "
          f"{sum(len(m[4]) for m in maps)} tunnels", file=sys.stderr)


if __name__ == "__main__":
    main()
