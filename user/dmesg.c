#include "kernel/types.h"
#include "kernel/riscv.h"
#include "kernel/param.h"
#include "user/user.h"

static char buf[DMESG_SIZE + 1];

int
main(void)
{
  int n = dmesg(buf, sizeof(buf));
  if(n < 0 || write(1, buf, n) != n){
    fprintf(2, "dmesg: cannot read or print kernel log\n");
    exit(1);
  }
  exit(0);
}
