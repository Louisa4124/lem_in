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


# Dinic
