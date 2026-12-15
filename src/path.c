#include "path.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

path* Pnew(int len)
{
    path* p;

    if (len < 0) return NULL;

    p = malloc(sizeof(path));
    if (!p) return NULL;
    p->nodes = calloc(2 * len, sizeof(int));

    // TODO: set len = 0, add capa = len
    p->len = len;

    if (!p->nodes)
    {
        free(p);
        return NULL;
    }

    return (p);
}

void Pfree(path* p)
{
    if (p->nodes) free(p->nodes);
    free(p);
}

void Pprint(path* p)
{
    int i;

    if (!p || p->len == 0)
    {
        printf("path: empty\n");
        return;
    }

    printf("path (len %d): ", p->len - 2);

    i = 0;
    while (i < p->len)
    {
        printf("[%d", p->nodes[i]);
        if (p->nodes[i + p->len]) printf(" L%d ]", p->nodes[i + p->len]);
        else printf("]");
        i++;
        if (i < p->len) printf("-");
    }
    printf("\n");
}
