#include "types.h"
#include "param.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"
#include "dmesg.h"
#include <stdarg.h>

static struct {
  struct spinlock lock;
  char data[DMESG_SIZE];
  int head;       // oldest byte
  int tail;       // next write position
  int used;       // number of stored bytes, from 0 to DMESG_SIZE
  int partial;    // the beginning of the oldest line was overwritten
} ring;

// 0 - no logging, -1 - log forever, positive - number of ticks left
static int remaining[LOG_NCLASS];

void
dmesginit(void)
{
  initlock(&ring.lock, "dmesg");
}

// hold ring.lock for writing the whole message
static void
ringputc(int c)
{
  if(ring.used == DMESG_SIZE){
    ring.partial = ring.data[ring.head] != '\n';
    ring.head = (ring.head + 1) % DMESG_SIZE;
  } else {
    ring.used++;
  }
  ring.data[ring.tail] = c;
  ring.tail = (ring.tail + 1) % DMESG_SIZE;
}

static const char digits[] = "0123456789abcdef";

static void
ringnumber(uint64 x, int base, int negative)
{
  char buf[21];
  int i = 0;

  if(negative)
    x = 0 - x;
  do {
    buf[i++] = digits[x % base];
  } while((x /= base) != 0);

  if(negative)
    buf[i++] = '-';
  while(i > 0)
    ringputc(buf[--i]);
}

static void
ringpointer(uint64 x)
{
  ringputc('0');
  ringputc('x');
  for(int i = 0; i < sizeof(uint64) * 2; i++, x <<= 4)
    ringputc(digits[x >> (sizeof(uint64) * 8 - 4)]);
}

static void
ringformat(const char *fmt, va_list ap)
{
  while(*fmt){
    if(*fmt != '%'){
      ringputc(*fmt++);
      continue;
    }
    fmt++;
    const char *start = fmt;
    int longs = 0;
    while(longs < 2 && *fmt == 'l'){
      longs++;
      fmt++;
    }
    int spec = *fmt;
    if(spec == 'd'){
      long long n;
      if(longs == 2)
        n = va_arg(ap, long long);
      else if(longs == 1)
        n = va_arg(ap, long);
      else
        n = va_arg(ap, int);
      ringnumber(n, 10, n < 0);
    } else if(spec == 'u' || spec == 'x'){
      uint64 n;
      if(longs == 2)
        n = va_arg(ap, unsigned long long);
      else if(longs == 1)
        n = va_arg(ap, unsigned long);
      else
        n = va_arg(ap, uint);
      ringnumber(n, spec == 'u' ? 10 : 16, 0);
    } else if(longs == 0 && spec == 'p'){
      ringpointer((uint64)va_arg(ap, void*));
    } else if(longs == 0 && spec == 's'){
      const char *s = va_arg(ap, char*);
      if(s == 0)
        s = "(null)";
      while(*s)
        ringputc(*s++);
    } else if(longs == 0 && spec == '%'){
      ringputc('%');
    } else {
      // Preserve unknown conversions literally. Ignore a trailing bare '%'.
      fmt = start;
      if(*fmt == 0)
        break;
      ringputc('%');
      ringputc(*fmt);
    }
    fmt++;
  }
}

static void
record(int event, const char *fmt, va_list ap)
{
  // Lock order: tickslock -> ring.lock. Reserving the ring before releasing
  // tickslock keeps timestamps in write order even on different CPUs.
  acquire(&tickslock);
  if(event != LOG_NCLASS && remaining[event] == 0){
    release(&tickslock);
    return;
  }
  uint now = ticks;
  acquire(&ring.lock);
  release(&tickslock);

  ringputc('[');
  ringnumber(now, 10, 0);
  ringputc(']');
  ringputc(' ');
  ringformat(fmt, ap);
  ringputc('\n');
  release(&ring.lock);
}

void
pr_msg(const char *fmt, ...)
{
  va_list ap;
  va_start(ap, fmt);
  record(LOG_NCLASS, fmt, ap); // unconditional kernel message
  va_end(ap);
}

void
logevent(int event, const char *fmt, ...)
{
  va_list ap;
  va_start(ap, fmt);
  record(event, fmt, ap);
  va_end(ap);
}

int
logconfigure(int mask, int duration)
{
  if(mask == 0 || (mask & ~LOG_ALL) || duration < LOG_FOREVER)
    return -1;
  acquire(&tickslock);
  for(int i = 0; i < LOG_NCLASS; i++)
    if(mask & LOG_MASK(i))
      remaining[i] = duration;
  release(&tickslock);
  return 0;
}

void
logtick(void)
{
  for(int i = 0; i < LOG_NCLASS; i++)
    if(remaining[i] > 0)
      remaining[i]--;
}

int
dmesgread(uint64 dst, int size)
{
  pagetable_t pt = myproc()->pagetable;
  int result = -1;
  if(size < 1)
    return -1;

  acquire(&ring.lock);
  int start = ring.head;
  int len = ring.used;
  if(ring.partial){
    while(len > 0){
      char c = ring.data[start];
      start = (start + 1) % DMESG_SIZE;
      len--;
      if(c == '\n')
        break;
    }
  }

  if(len < size){
    int first = DMESG_SIZE - start;
    if(first > len)
      first = len;
    if(copyout(pt, dst, ring.data + start, first) == 0 &&
       copyout(pt, dst + first, ring.data, len - first) == 0 &&
       copyout(pt, dst + len, "", 1) == 0)
      result = len;
  }
  release(&ring.lock);
  return result;
}
