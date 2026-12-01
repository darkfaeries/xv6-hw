#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "fs.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "file.h"
#include "stat.h"
#include "proc.h"

// enable debug flag; all processes share
static _Atomic int mutex_debug_enabled;

uint64
sys_mutex_debug(void)
{
  int enabled;
  argint(0, &enabled);
  if(enabled != 0 && enabled != 1)
    return -1;
  mutex_debug_enabled = enabled;
  return 0;
}

struct file*
mutexalloc(void)
{
  struct file *f = filealloc();
  if(f == 0)
    return 0;

  struct sleeplock *lock = kalloc();
  if(lock == 0){
    fileclose(f);
    return 0;
  }

  initsleeplock(lock, "mutex");
  f->mutex = lock;
  f->readable = 0;
  f->writable = 0;
  f->type = FD_MUTEX;
  if(mutex_debug_enabled)
    printf("mutexalloc: kalloc %p\n", (void*)lock);
  return f;
}

int
mutexunlock(struct sleeplock *lock)
{
  if (!holdingsleep(lock)) return -1;
  releasesleep(lock);
  return 0;
}

void
mutexclose(struct sleeplock *lock)
{
  if(mutex_debug_enabled)
    printf("mutexclose: kfree %p\n", (void*)lock);
  kfree(lock);
}
