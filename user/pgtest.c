#include "kernel/types.h"
#include "kernel/riscv.h"
#include "user/user.h"

#define AD (PTE_A | PTE_D)
#define CHECK(expr) do { if(!(expr)) fail(#expr); } while(0)
// write in macro so it doesn't use the stack
#define HEADING(s) write(1, s "\n", sizeof(s))

static volatile int global;

static void
fail(const char *expr)
{
  fprintf(2, "pgtest failed: %s\n", expr);
  exit(1);
}

int
main(void)
{
  volatile int local = 0, array[8] = {0};
  int size = 3 * PGSIZE;

  CHECK(pgclear(&global, sizeof(global), PTE_D) == 0);
  int before = pgcheck(&global, sizeof(global), PTE_D);
  global = 1;
  int after = pgcheck(&global, sizeof(global), PTE_D);
  printf("pgcheck D: before write = %d, after write = %d\n", before, after);
  CHECK(before == 0 && after == 1);

  HEADING("start");
  pgprint();
  volatile char *heap = malloc(size);
  CHECK(heap != 0);
  uint64 heap_end = (uint64)heap + size;
  CHECK((uint64)heap % PGSIZE == 0);
  uint64 stack = PGROUNDDOWN((uint64)&local);
  uint64 guard = stack - PGSIZE;
  HEADING("after allocating three heap pages");
  pgprint();
  CHECK(pgcheck(heap, size, AD) == 0);

  global = 1;
  CHECK(pgcheck(&global, sizeof(global), PTE_D) == 1);
  HEADING("after clearing A and D");
  // exec puts a guard page between the image and the user stack
  CHECK(pgclear(0, guard, AD) == 0);
  CHECK(pgclear((void*)stack, heap_end - stack, AD) == 0);
  pgprint();

  HEADING("after reads");
  (void)global;
  (void)local;
  (void)array[3];
  (void)heap[PGSIZE];
  pgprint();
  CHECK(pgcheck(&global, sizeof(global), PTE_A) == 1);
  CHECK(pgcheck(&global, sizeof(global), PTE_D) == 0);
  CHECK(pgcheck(&local, sizeof(local), PTE_A) == 1);
  CHECK(pgcheck(&array[3], sizeof(array[3]), PTE_A) == 1);
  CHECK(pgcheck(heap, size, PTE_A) == 1);
  CHECK(pgcheck(heap, size, PTE_D) == 0);
  CHECK(pgcheck(heap, PGSIZE, AD) == 0);
  CHECK(pgcheck(heap + 2 * PGSIZE, PGSIZE, AD) == 0);

  HEADING("after writes");
  global = 2;
  local = 2;
  array[3] = 3;
  heap[2 * PGSIZE] = 4;
  pgprint();
  CHECK(pgcheck(&global, sizeof(global), PTE_D) == 1);
  CHECK(pgcheck(&local, sizeof(local), PTE_D) == 1);
  CHECK(pgcheck(&array[3], sizeof(array[3]), PTE_D) == 1);
  CHECK(pgcheck(heap + 2 * PGSIZE - 1, 2, PTE_D) == 1);
  CHECK(pgcheck(heap + PGSIZE, PGSIZE, PTE_D) == 0);
  (void)heap[0];
  CHECK(pgclear(heap + 2 * PGSIZE - 1, 2, PTE_A) == 0);
  CHECK(pgcheck(heap + PGSIZE, 2 * PGSIZE, PTE_A) == 0);
  CHECK(pgcheck(heap, 1, PTE_A) == 1);
  CHECK(pgcheck(heap, size, PTE_D) == 1);
  (void)heap[PGSIZE];
  CHECK(pgclear(heap, size, PTE_D) == 0);
  CHECK(pgcheck(heap, size, PTE_D) == 0);
  CHECK(pgcheck(heap, size, PTE_A) == 1);

  int through_guard = guard + 1 - (uint64)&global;
  CHECK(pgcheck(&global, through_guard, AD) == -1);
  CHECK(pgclear(&global, through_guard, AD) == -1);
  CHECK(pgcheck(&global, sizeof(global), PTE_D) == 1);
  CHECK(pgcheck(heap, size, 0) == -1);
  CHECK(pgclear(heap, size, PTE_R | PTE_A) == -1);
  CHECK(pgcheck(heap, -1, AD) == -1);
  CHECK(pgclear((void*)-1, 2, AD) == -1);
  CHECK(pgcheck(heap + size - 1, 2, AD) == -1);
  CHECK(pgclear(heap, 0, AD) == 0);
  CHECK(pgcheck(heap, 0, AD) == 0);

  free((void*)heap);
  HEADING("after freeing the heap");
  pgprint();
  
  // free leaves the pages mapped
  CHECK(pgcheck((void*)(heap_end - 1), 1, AD) >= 0);
  CHECK(pgcheck((void*)heap_end, 1, AD) == -1);
  printf("pgtest: OK\n");
  exit(0);
}
