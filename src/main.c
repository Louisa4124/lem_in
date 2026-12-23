#include "adjlist.h"
#include "libft.h"
#include "path.h"
#include <fcntl.h>
#include <stdbool.h>
#include <unistd.h>

typedef struct
{
    int V;            // number of vertices
    int E;            // number of edges
    int src;          // source vertice
    int sink;         // sink vertice
    int links[][2];   // edges
} map;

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

/*
Max flow is not always the best: the short path 0-1-2-5 (3 tunnels) uses a
room of each of the two disjoint paths of the max flow, 0-6-7-2-5 (4 tunnels)
and 0-1-3-4-8-5 (5 tunnels).
1 ant: 3 turns vs 4, 2 ants: 4 vs 5, 3-4 ants: equal, 5 ants: 7 vs 6.

  [0]---[6]---[7]
   |           |
  [1]---------[2]
   |           |
  [3]-[4]-[8]-[5]
*/

map ex_4 = {
.V = 9,
.E = 10,
.src = 0,
.sink = 5,
.links = {
    { 0, 1 },
    { 1, 2 },
    { 2, 5 },
    { 1, 3 },
    { 3, 4 },
    { 4, 8 },
    { 8, 5 },
    { 0, 6 },
    { 6, 7 },
    { 7, 2 },
}
};

int g_ants = 3;

bool pathFinder(adjlist* adj, int V, int src, int sink, int ants, t_list** paths);
void pathRunner(t_list* paths, int ants);

int main(void)
{
    t_list* paths   = NULL;
    map*    current = &ex_3;

    // create adjacency list from the edges list
    adjlist* adj = ALnew(current->V);

    for (int i = 0; i < current->E; i++)
    {
        printf("(%d<->%d) ", current->links[i][0], current->links[i][1]);
        ALadd(adj, current->links[i][0], current->links[i][1]);
        ALadd(adj, current->links[i][1], current->links[i][0]);
    }
    printf("\n");
    printf("adjacency list:\n");
    ALprint(adj);

    int r = pathFinder(adj, current->V, current->src, current->sink, g_ants, &paths);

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
