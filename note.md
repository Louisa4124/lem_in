# Edmon-Klap

0. flow = 0;

1. loop:
```c
 path = bfs();
 if !path, goto 3.
 pathFlow = 1; (should be min(residual(pathEdges));)
     for each edge in path:
     updateResidual(residual, edge, flow)
     {
          residual[edge.u][edge.v] -= f;
          residual[edge.v][edge.u] += f;
     }
 append(paths, path);
residual[u][v] // remaning of forward edge
residual[v][u] // remaning of reverse edge
```

3. return max flow
need to parse residual to reform path
loop on each path
 for each edge, check if residual cancel,
 if yes: find with wich path and inverse.
```c
      /-> t
s -> a -> b
\ -> b -> a
     \ -> t

res:
[a][b] = 0
[b][a] = 0
```

# impl

## how to check the capacity
we use a simple trick, here if a room has a predecessor, it mean there is a path going throuh, so the room is full
has a predecessor == is full

## how to keep track of the path while in the bfs?
keep an array of previous and next room
the path is not readed linearly but decomposed between rooms
that path representation is disjointed from the paht traced by the graph
