# Vector: a growable array in C

Plan for a contiguous array that grows by itself when it is full. It is the
building block for "rows sized to the real number of neighbours" (`ALGO.md`
section 12, option 3), and it can also replace the queue's grow code and the
`t_list`s of the parser.

## Constraint: allowed functions

The subject allows only `malloc`, `free`, `read`, `write`, `strerror`,
`perror` and `exit` in the mandatory part. `realloc` is not on the list. The
current code already uses functions outside it: `queue.c` uses `realloc` and
`memmove`, `adjlist.c` uses `calloc`, and debug output uses `printf`.

**Plan: use `realloc` first, replace it later.** All growth goes through one
function, so switching costs one function body and nothing else:

```c
// resize a block from old_size to new_size bytes, keeping its content.
// On failure, return NULL and leave p untouched (same contract as realloc).
static void* Vresize(void* p, size_t old_size, size_t new_size)
{
    (void) old_size; // unused until realloc is replaced
    return realloc(p, new_size);
}
```

- **`old_size` is in the signature from the start.** `realloc` does not need
  it, but the replacement does (`malloc` new, `ft_memcpy` `old_size` bytes,
  `free` old), and only the vector knows it (`cap`). With it already there,
  no caller changes on the switch.
- **Nothing else calls `realloc`.** The queue's grow code should go through
  the vector too (step 4), so there is a single place to replace.
- **Before the defence**, replace the body, or check the forbidden-function
  rules for this project and move `Vresize` to the bonus part if `realloc`
  is accepted there with a justification.

## Layout

```c
typedef struct {
    int  len;  // elements in use
    int  cap;  // elements that fit in data
    int* data; // NULL while cap == 0
} ivec;
```

- **Typed, not generic.** An `int` vector covers everything the solver
  needs (neighbour ids, states, path rooms). The compiler knows the element
  size, so `data[i]` is a plain load. A generic version (`void*` plus an
  element size and a `memcpy` on each push) costs more on every access. Add
  it only if a struct ever needs storing, by value, as described in the note
  at the top of `queue.c`.
- **`int` for `len` and `cap`**, like the room ids in the rest of the code.
  The limit is 2^31 elements (8 GB of ints), far beyond any map.
- **The struct lives by value**, on the stack or in an array, like `queue`.
  `Vfree` frees `data` only.

## Growth

- **Double the capacity when full.** `n` pushes then copy fewer than `2n`
  elements in total, so a push costs `O(1)` on average. `realloc` can
  sometimes extend the block in place and skip the copy; the `malloc` plus
  copy replacement never can, so ×2 (fewer copies than ×1.5) is the safer
  factor for both.
- **Allocate on the first push** (`cap` starts at 0, `data` at NULL). An
  empty vector costs nothing: important for an array of one vector per room,
  where many rooms have few tunnels. The first allocation takes a small
  minimum (`VEC_MIN_CAP`, 4 for example) rather than 1: starting at 1 takes
  three allocations (capacity 1, 2, then 4) for the first four pushes.
- **Check for overflow** before doubling (`cap > INT_MAX / 2`) and before
  computing the byte size.
- **On failure, change nothing.** Keep the old block, return `false`, and let
  the caller decide. Callers must check the result, unlike `visit` in
  `bfs.c`, which ignores the result of `Qpush`.

## API

```c
void Vinit(ivec* v);                // len = cap = 0, data = NULL
void Vfree(ivec* v);                // free data, back to the Vinit state
bool Vreserve(ivec* v, int n);      // make cap >= n, one allocation at most
bool Vpush(ivec* v, int x);         // grow if full, then append
void Vclear(ivec* v);               // len = 0, keep the memory for reuse

static inline int  Vlen(const ivec* v) { return v->len; }
static inline int  Vat(const ivec* v, int i) { return v->data[i]; }
static inline int* Vref(ivec* v, int i) { return &v->data[i]; }
```

- `Vpush` splits a fast path from a slow path: when `len < cap` it only
  writes and increments, so the grow code (in its own function) stays out of
  the common case.
- `Vat` does no bounds check, like `ALnext` today. An `assert` can be added
  for the sanitizer builds and compiled out with `-DNDEBUG`.
- No shrink on pop or clear. Shrinking and growing again around a threshold
  would copy the whole array each time.

## Performance notes

- **Contiguous memory.** Scanning a row (`ALhas`, `ALnext`) reads
  consecutive ints, which is cache friendly. A `t_list` costs one `malloc`
  per element plus a pointer hop per step, with nodes scattered in memory.
- **Reserve when the size is known.** If the parser counts the tunnels of
  each room first, `Vreserve` gives each row exactly one allocation and no
  copy at all.
- **Growth moves the data.** A pointer into `data` (from `Vref`, or
  `&v->data[i]`) is invalid after any push that grows the vector. Keep
  indices, not pointers.
- **Memory for the adjacency list** becomes `V` structs (16 bytes each) plus
  the real neighbours, at most twice their count, instead of `V * V` ints.
  For 5000 rooms with about 4 tunnels each, that is about 0.2 MB instead of
  100 MB.
- **When everything is known up front**, a single block of `2 * E` ints with
  an offset per room (`ALGO.md` section 12) beats one vector per room: one
  allocation, no spare capacity. The vector is for data that arrives one
  element at a time, such as a map being parsed.

## Steps

1. `include/vector.h` and `src/vector.c` with the `ivec` above, growing
   through `Vresize` (backed by `realloc`). The Makefile picks up the new
   source file by itself.
2. A throwaway test: pushes across several growths, a failed reserve leaves
   the vector untouched, `Vclear` then pushes again reuse the memory. Run it
   on the sanitizer build.
3. Switch `adjlist` to one `ivec` per room, keeping the `ALnew` / `ALadd` /
   `ALnext` / `ALcount` interface so `bfs` and `pathFinder` do not change.
   Check that `ex_1` .. `ex_3` print the same output, and rerun the 5000-room
   star benchmark from `ALGO.md` section 12.
4. Make the queue grow through `Vresize` instead of calling `realloc`
   itself. Its `memmove` (unwrapping the circular buffer) can become libft's
   `ft_memmove` at the same time.
5. Only if needed: the generic by-value version for structs.
6. Before the defence: replace the body of `Vresize` with `malloc`,
   `ft_memcpy` and `free`, then rerun step 3's checks.
