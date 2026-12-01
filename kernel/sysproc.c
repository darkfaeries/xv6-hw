#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"

uint64
sys_exit(void)
{
  int n;
  argint(0, &n);
  exit(n);
  return 0;  // not reached
}

uint64
sys_getpid(void)
{
  return myproc()->pid;
}

uint64
sys_fork(void)
{
  return fork();
}

uint64
sys_wait(void)
{
  uint64 p;
  argaddr(0, &p);
  return wait(p);
}

uint64
sys_sbrk(void)
{
  uint64 addr;
  int n;

  argint(0, &n);
  addr = myproc()->sz;
  if(growproc(n) < 0)
    return -1;
  return addr;
}

uint64
sys_sleep(void)
{
  int n;
  uint ticks0;

  argint(0, &n);
  if(n < 0)
    n = 0;
  acquire(&tickslock);
  ticks0 = ticks;
  while(ticks - ticks0 < n){
    if(killed(myproc())){
      release(&tickslock);
      return -1;
    }
    sleep(&ticks, &tickslock);
  }
  release(&tickslock);
  return 0;
}

uint64
sys_kill(void)
{
  int pid;

  argint(0, &pid);
  return kill(pid);
}

// return how many clock tick interrupts have occurred
// since start.
uint64
sys_uptime(void)
{
  uint xticks;

  acquire(&tickslock);
  xticks = ticks;
  release(&tickslock);
  return xticks;
}

uint64
sys_pgprint(void)
{
  vmprint(myproc()->pagetable);
  return 0;
}

static int
pageflags(int clear)
{
  struct proc *p = myproc();
  uint64 addr;
  int len, mask, found = 0;

  argaddr(0, &addr);
  argint(1, &len);
  argint(2, &mask);

  // check if mask valid
  if (mask == 0 || (mask & ~(PTE_A | PTE_D))) return -1;

  // check if [addr; addr + len] inside memory size 
  if (len < 0 || addr > p->sz || len > p->sz - addr) return -1;

  if (len == 0) return 0;

  uint64 start = PGROUNDDOWN(addr); 
  uint64 end = addr + len;

  // walk to find every page inside the buffer
  for (uint64 va = start; va < end; va += PGSIZE) {
    pte_t *pte = walk(p->pagetable, va, 0);
    if (pte == 0 || (*pte & (PTE_V | PTE_U)) != (PTE_V | PTE_U))
      return -1;
    if (*pte & mask)
      found = 1;
  }

  // if we only checked for flags and found them, return 
  if (!clear) return found;

  // buffer now valid; we can modify flags
  for (uint64 va = start; va < end; va += PGSIZE) {
    *walk(p->pagetable, va, 0) &= ~mask;
  }

  return 0;
}

uint64
sys_pgclear(void)
{
  return pageflags(1);
}

uint64
sys_pgcheck(void)
{
  return pageflags(0);
}
