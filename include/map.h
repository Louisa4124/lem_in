#ifndef MAP_H
#define MAP_H

// hardcoded graph, used until the parsing is plugged to the solver
typedef struct {
  int V;          // number of vertices
  int E;          // number of edges
  int src;        // source vertice
  int sink;       // sink vertice
  int links[][2]; // edges
} map;

typedef struct {
  const char *name;
  map *m;
} map_entry;

// generated maps, see tools/gen_maps.py (src/maps_big.c)
extern map_entry g_big_maps[];
extern const int g_big_maps_len;

#endif
