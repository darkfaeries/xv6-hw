#include "kernel/types.h"
#include "kernel/dmesg.h"
#include "user/user.h"

static void
usage(void)
{
  fprintf(2, "usage: logctl on|off|TICKS syscall|irq|proc|exec|all ...\n");
  exit(1);
}

static int
duration(char *s)
{
  if(strcmp(s, "on") == 0)
    return LOG_FOREVER;
  if(strcmp(s, "off") == 0)
    return 0;

  int ticks = 0;
  for(; *s; s++){
    if(*s < '0' || *s > '9')
      usage();
    int digit = *s - '0';
    if(ticks > (2147483647 - digit) / 10)
      usage();
    ticks = ticks * 10 + digit;
  }
  if(ticks == 0)
    usage();
  return ticks;
}

int
main(int argc, char **argv)
{
  static const char *names[LOG_NCLASS] = {
    [LOG_SYSCALL] = "syscall", [LOG_IRQ] = "irq",
    [LOG_PROC] = "proc", [LOG_EXEC] = "exec",
  };
  if(argc < 3)
    usage();
  int ticks = duration(argv[1]);
  int mask = 0;
  for(int i = 2; i < argc; i++){
    if(strcmp(argv[i], "all") == 0){
      mask |= LOG_ALL;
      continue;
    }
    int event;
    for(event = 0; event < LOG_NCLASS; event++)
      if(strcmp(argv[i], names[event]) == 0)
        break;
    if(event == LOG_NCLASS)
      usage();
    mask |= LOG_MASK(event);
  }
  exit(logctl(mask, ticks) < 0);
}
