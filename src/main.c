#include "adjency.h"
#include "libft.h"
#include "path.h"
#include <fcntl.h>
#include <stdbool.h>
#include <unistd.h>

// WARNING: infinite loop if src has a direct path to sink

typedef struct
{
    int V;
    int E;
    int src;
    int sink;
    int links[][2];
} map;

/* [0]-[2]-[3]-[1] */

map ex_1 = {
.V = 3,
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
.V = 4,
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

bool pathFinder(adjacency* adj, int V, int src, int sink, t_list** paths);
void pathRunner(t_list* paths, int ants);

int main(void)
{
    t_list* paths   = NULL;
    map*    current = &ex_3;

    // create adjacency list from the edges list
    adjacency* adj = Anew(current->V);

    for (int i = 0; i < current->E; i++)
    {
        printf("(%d<->%d) ", current->links[i][0], current->links[i][1]);
        AaddAdjToNode(adj, current->links[i][0], current->links[i][1]);
        AaddAdjToNode(adj, current->links[i][1], current->links[i][0]);
    }
    printf("\n");
    printf("adjacency list:\n");
    Aprint(adj);

    int r = pathFinder(adj, current->V, current->src, current->sink, &paths);

    if (!r)
    {
        printf("no path found...\n");
        return (0);
    }

    // if n path == n ajd from src, go to run
    // else, go to pathfinder with dfs
    // pathFinder(... dfs)
    //
    // compare total lenght of each set / ants


    printf("paths:\n");
    ft_lstiter(paths, (void (*)(void*)) Pprint);

    pathRunner(paths, g_ants);

    ft_lstclear(&paths, (void (*)(void*)) Pfree);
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
