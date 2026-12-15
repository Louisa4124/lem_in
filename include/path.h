#ifndef PATH_H
#define PATH_H

typedef struct s_path {
  int len;
  int *nodes;
} path;

path *Pnew(int len);
void Pfree(path *p);

void Pprint(path *p);

#define VVCAST (void (*)(void *))

#endif
