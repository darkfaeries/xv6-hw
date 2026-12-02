#include "types.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "defs.h"

static struct spinlock rtclock;

void
rtcinit(void)
{
  initlock(&rtclock, "rtc");
}

static uint32
readreg(uint64 addr)
{
  return *(volatile uint32 *)addr;
}

uint64
rtcread(void)
{
  // don't let anyone else read until we are finished
  acquire(&rtclock);
  uint32 low = readreg(RTC_LOW);
  uint32 high = readreg(RTC_HIGH);
  release(&rtclock);
  return ((uint64)high << 32) | low;
}
