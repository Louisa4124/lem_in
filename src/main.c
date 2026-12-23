#include "adjlist.h"
#include "libft.h"
#include "map.h"
#include "path.h"
#include <fcntl.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// WARNING: infinite loop if src has a direct path to sink


/* [0]-[2]-[3]-[1] */

map ex_1 = {
.V = 4,
.E = 3,
.src = 0,
.sink = 1,
.links = {
  {0,2},
  {2,3},
  {3,1},
}
};

/*
  [0]
 /   \
[1]  [2]
 |    |
 |   [3]
 \   /
  [4]

*/

map ex_2 = {
.V = 5,
.E = 5,
.src = 0,
.sink = 4,
.links = {
    { 0, 1 },
    { 0, 2 },
    { 1, 4 },
    { 2, 3 },
    { 3, 4 },
}
};

/*
    [0]
   /  |
 [3] [1]--[5]
 /    |    |
[4]--[2] [6]
      |  /
      [7]
*/

map ex_3 = {
.V = 8,
.E = 9,
.src = 0,
.sink = 7,
.links = {
    { 0, 1 },
    { 0, 3 },
    { 1, 2 },
    { 1, 5 },
    { 2, 4 },
    { 2, 7 },
    { 3, 4 },
    { 5, 6 },
    { 6, 7 },
}
};

int g_ants = 3;
int g_ends = 0;
// debug prints (tunnel list, adjacency list, bfs walks): on for small maps
// only, forced on/off with the LEMIN_DEBUG environment variable (1 or 0)
int g_debug = 1;

#define DEBUG_MAX_V 20

bool pathFinder(adjlist* adj, int V, int src, int sink, t_list** paths);
void pathRunner(t_list* paths, int ants);

static map_entry g_examples[] = {
    { "ex_1", &ex_1 },
    { "ex_2", &ex_2 },
    { "ex_3", &ex_3 },
};

static map* findMap(const char* name)
{
    for (size_t i = 0; i < sizeof(g_examples) / sizeof(*g_examples); i++)
        if (!strcmp(g_examples[i].name, name)) return g_examples[i].m;
    for (int i = 0; i < g_big_maps_len; i++)
        if (!strcmp(g_big_maps[i].name, name)) return g_big_maps[i].m;
    return NULL;
}

static void listMaps(void)
{
    for (size_t i = 0; i < sizeof(g_examples) / sizeof(*g_examples); i++)
        printf("%s\n", g_examples[i].name);
    for (int i = 0; i < g_big_maps_len; i++) printf("%s\n", g_big_maps[i].name);
}

// usage: ./lem_in [map [ants]]     run one hardcoded map (default: ex_3, 3 ants)
//        ./lem_in --list           print the name of every map
int main(int argc, char** argv)
{
    t_list* paths   = NULL;
    map*    current = &ex_3;
    char*   dbg     = getenv("LEMIN_DEBUG");

    if (argc > 1 && !strcmp(argv[1], "--list"))
    {
        listMaps();
        return (0);
    }
    if (argc > 1) current = findMap(argv[1]);
    if (argc > 2) g_ants = atoi(argv[2]);
    if (!current || argc > 3 || g_ants < 0)
    {
        fprintf(stderr, "usage: %s [map [ants]] | --list\n", argv[0]);
        return (1);
    }
    g_debug = dbg ? atoi(dbg) : current->V <= DEBUG_MAX_V;

    // create adjacency list from the edges list
    adjlist* adj = ALnew(current->V);

    if (!adj)
    {
        fprintf(stderr, "adjacency list allocation failed\n");
        return (1);
    }
    for (int i = 0; i < current->E; i++)
    {
        if (g_debug) printf("(%d<->%d) ", current->links[i][0], current->links[i][1]);
        ALadd(adj, current->links[i][0], current->links[i][1]);
        ALadd(adj, current->links[i][1], current->links[i][0]);
    }
    if (g_debug)
    {
        printf("\n");
        printf("adjacency list:\n");
        ALprint(adj);
    }

    int r = pathFinder(adj, current->V, current->src, current->sink, &paths);

    if (!r)
    {
        printf("no path found...\n");
        ALfree(adj);
        return (0);
    }

    printf("paths:\n");
    ft_lstiter(paths, (void (*)(void*)) Pprint);

    pathRunner(paths, g_ants);

    ft_lstclear(&paths, (void (*)(void*)) Pfree);
    ALfree(adj);
    return (0);
}

/*
int main(int argc, char **argv)
{
    int         fd;
    t_lem	    lem;

    lem.nb_ants = 0;
    lem.rooms = NULL;
    lem.room_count = 0;

    if (argc > 2)
    {
        ft_putendl_fd("Error: Too many arguments", 2);
        return (1);
    }

    if (argc == 2)
    {
        fd = open(argv[1], O_RDONLY);
        if (fd < 0)
        {
            ft_putendl_fd("Error: Could not open file", 2);
            return (1);
        }
        ft_printf("Ant farm : %s\n", argv[1]);
        parse_ant_farm(fd, &lem);
        close(fd);
    }

    // est ce que on fait un truc la ??? jsp.. a mimi d'en decider

    return (0);
}
*/
