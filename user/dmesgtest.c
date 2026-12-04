#include "kernel/types.h"
#include "kernel/riscv.h"
#include "kernel/param.h"
#include "kernel/memlayout.h"
#include "kernel/dmesg.h"
#include "user/user.h"

static char buf[DMESG_SIZE + 2];
static char saved[DMESG_SIZE + 1];

static void
check(int ok, const char *what)
{
  if(!ok){
    logctl(LOG_ALL, 0);
    fprintf(2, "dmesgtest: FAIL: %s\n", what);
    exit(1);
  }
}

// check dmesg output contract
static int
snapshot(void)
{
  memset(buf, '!', sizeof(buf));
  int n = dmesg(buf, sizeof(buf) - 1);
  check(n >= 0 && n <= DMESG_SIZE, "snapshot size");
  check(buf[n] == 0 && strlen(buf) == n && buf[DMESG_SIZE + 1] == '!',
        "snapshot terminator and guard");
  return n;
}

static int
take(char **pos, const char *word)
{
  char *p = *pos;
  while(*word){
    if(*p++ != *word++)
      return 0;
  }
  *pos = p;
  return 1;
}

static uint
number(char **pos)
{
  char *s = *pos;
  check(*s >= '0' && *s <= '9', "expected a decimal field");
  uint n = 0;
  while(*s >= '0' && *s <= '9')
    n = 10 * n + (*s++ - '0');
  *pos = s;
  return n;
}

// Разбираем весь префикс и ищем обязательный перевод строки. Если запись
// разорвана конкурентной записью, последующая проверка полей также упадёт.
static char *
nextline(char **pos, uint *tick)
{
  char *s = *pos;
  check(take(&s, "["), "start of complete record");
  *tick = number(&s);
  check(take(&s, "] "), "timestamp separator");
  char *end = strchr(s, '\n');
  check(end != 0, "missing newline");
  *end = 0;
  *pos = end + 1;
  return s;
}

// Абсолютное смещение в снимке меняется, когда кольцо вытесняет старые
// байты. Оставляем различимую метку перед сценарием и ищем её заново в
// следующем снимке. Поэтому тест можно повторять даже при полном кольце.
static void
mark(void)
{
  logctl(LOG_MASK(LOG_SYSCALL), LOG_FOREVER);
  uptime();
  logctl(LOG_MASK(LOG_SYSCALL), 0);
}

static char *
since_mark(void)
{
  snapshot();
  int self = getpid();
  char *after = 0;
  for(char *line = buf; *line; ){
    char *end = strchr(line, '\n');
    check(end != 0, "partial line in snapshot");
    char *s = strchr(line, ']');
    if(s && s < end && take(&s, "] syscall pid=") && number(&s) == self &&
       take(&s, " name=dmesgtest call=uptime\n")){
      // Следующая строка — сам logctl, который выключил метку.
      char *stop = strchr(s, '\n');
      check(stop != 0, "incomplete test marker");
      after = stop + 1;
    }
    line = end + 1;
  }
  check(after != 0, "test marker was overwritten");
  return after;
}

static void
test_read(void)
{
  printf("dmesgtest: testing read\n");
  // save previous dmesg read; without tracing, we should get the same buffer next time
  int n = snapshot();
  memcpy(saved, buf, n + 1);
  check(n > 0 && snapshot() == n && memcmp(buf, saved, n + 1) == 0,
        "reading does not consume records");

  // testing bad parameters
  memset(buf, '!', sizeof(buf));
  check(dmesg(buf, n) == -1 && buf[0] == '!', "short buffer");
  check(dmesg(buf, 0) == -1 && dmesg(buf, -1) == -1, "invalid sizes");
  check(dmesg((char *)-1, n + 1) == -1, "unmapped address");
  check(dmesg(buf, n + 1) == n && memcmp(buf, saved, n + 1) == 0 &&
        buf[n + 1] == '!', "exact fit");
  check(logctl(0, 1) == -1 && logctl(LOG_ALL + 1, 0) == -1 &&
        logctl(LOG_ALL, -2) == -1, "invalid configuration");
}

static void
test_timeout(void)
{
  printf("dmesgtest: testing ticks timeout\n");
  // turn proc on forever, syscall for 3 ticks. we should get one getpid syscall
  mark();
  uint before = uptime();
  check(logctl(LOG_MASK(LOG_PROC), LOG_FOREVER) == 0, "enable proc");
  check(logctl(LOG_MASK(LOG_SYSCALL), 3) == 0, "enable timed syscalls");
  int self = getpid();
  sleep(4);
  uint after = uptime();
  char *pos = since_mark();
  int found = 0;
  while(*pos){
    uint tick;
    char *s = nextline(&pos, &tick);
    if(take(&s, "syscall pid=") && number(&s) == self &&
       strcmp(s, " name=dmesgtest call=getpid") == 0){
      check(tick - before <= after - before, "timestamp outside uptime interval");
      found++;
    }
  }
  check(found == 1, "getpid before expiry");

  // syscalls no longer log, but proc continues working
  int end = snapshot();
  memcpy(saved, buf, end + 1);
  getpid();
  check(snapshot() == end && memcmp(buf, saved, end + 1) == 0, "syscalls after expiry");
  mark();
  int pid = fork();
  check(pid >= 0, "fork after expiry");
  if(pid == 0)
    exit(7);
  int status;
  check(wait(&status) == pid && status == 7, "wait after expiry");
  logctl(LOG_ALL, 0);
  pos = since_mark();
  uint tick;
  char *s = nextline(&pos, &tick);
  check(take(&s, "fork parent=") && number(&s) == self &&
        take(&s, " child=") && number(&s) == pid && *s == 0, "fork after expiry");
  s = nextline(&pos, &tick);
  check(take(&s, "exit pid=") && number(&s) == pid &&
        take(&s, " parent=") && number(&s) == self &&
        strcmp(s, " status=7") == 0 && *pos == 0, "exit after expiry");
}

#define WORKERS 4
#define CALLS   6

static void
test_processes(void)
{
  printf("dmesgtest: testing processes\n");
  // create WORKERS children and make them CALLS do getpid syscalls and exec
  mark();
  int self = getpid(), ids[WORKERS], gate[2];
  int stage[WORKERS] = {0}, calls[WORKERS] = {0};
  check(pipe(gate) == 0, "pipe");
  logctl(LOG_ALL & ~LOG_MASK(LOG_IRQ), LOG_FOREVER);
  for(int i = 0; i < WORKERS; i++){
    ids[i] = fork();
    check(ids[i] >= 0, "fork worker");
    if(ids[i] == 0){
      char byte;
      close(gate[1]);
      if(read(gate[0], &byte, 1) != 0)
        exit(1);
      close(gate[0]);
      for(int j = 0; j < CALLS; j++)
        getpid();
      // children read the journal concurrently, but must get whole strings
      int n = snapshot();
      check(n > 0 && buf[n - 1] == '\n', "snapshot during concurrent writes");
      char *args[] = { "echo", 0 };
      exec("/echo", args);
      exit(1);
    }
  }
  close(gate[0]);
  close(gate[1]);
  for(int i = 0; i < WORKERS; i++){
    int status;
    check(wait(&status) > 0 && status == 0, "worker status");
  }
  logctl(LOG_ALL, 0);

  // Порядок событий между разными детьми произволен. Для каждого PID
  // требуем ровно один fork, CALLS вызовов getpid под старым именем,
  // успешный exec с точным путём и один exit с исходным родителем.
  char *pos = since_mark();
  uint previous = 0;
  while(*pos){
    uint tick;
    char *s = nextline(&pos, &tick);
    check(tick >= previous, "timestamp order");
    previous = tick;
    int pid, event;
    if(take(&s, "fork parent=")){
      check(number(&s) == self && take(&s, " child="), "fork parent");
      pid = number(&s);
      check(*s == 0, "fork fields");
      event = LOG_PROC;
    } else if(take(&s, "syscall pid=")){
      pid = number(&s);
      if(strcmp(s, " name=dmesgtest call=getpid") != 0)
        continue;
      event = LOG_SYSCALL;
    } else if(take(&s, "exec pid=")){
      pid = number(&s);
      check(strcmp(s, " path=/echo") == 0, "exec path");
      event = LOG_EXEC;
    } else {
      check(take(&s, "exit pid="), "unexpected event class");
      pid = number(&s);
      check(take(&s, " parent=") && number(&s) == self &&
            strcmp(s, " status=0") == 0, "exit fields");
      event = -1;
    }
    int i = 0;
    while(i < WORKERS && ids[i] != pid)
      i++;
    check(i < WORKERS, "worker pid");
    if(event == LOG_PROC){
      check(stage[i] == 0, "duplicate fork");
      stage[i] = 1;
    } else if(event == LOG_SYSCALL){
      check(stage[i] == 1, "getpid outside worker lifetime");
      calls[i]++;
    } else if(event == LOG_EXEC){
      check(stage[i] == 1 && calls[i] == CALLS, "missing calls before exec");
      stage[i] = 2;
    } else {
      check(stage[i] == 2, "exit before exec");
      stage[i] = 3;
    }
  }
  for(int i = 0; i < WORKERS; i++)
    check(stage[i] == 3, "missing worker exit");
}

static void
test_irq(void)
{
  // test UART from printf and virtio from dir creation
  mark();
  logctl(LOG_MASK(LOG_IRQ), LOG_FOREVER);
  printf("dmesgtest: testing UART and virtio\n");
  check(mkdir("dmesgtest.irq") == 0, "create temporary directory");
  check(unlink("dmesgtest.irq") == 0, "remove temporary directory");
  sleep(2);
  logctl(LOG_ALL, 0);
  int uart = 0, disk = 0;
  char *pos = since_mark();
  while(*pos){
    uint tick;
    char *s = nextline(&pos, &tick);
    check(take(&s, "irq="), "non-IRQ event");
    int irq = number(&s);
    if(irq == UART0_IRQ && take(&s, " UART rx=")){
      number(&s);
      check(take(&s, " tx="), "UART fields");
      number(&s);
      uart++;
    } else {
      check(irq == VIRTIO0_IRQ && take(&s, " virtio completed="),
            "unexpected IRQ (including timer)");
      disk += number(&s);
    }
    check(*s == 0, "IRQ line ending");
  }
  check(uart > 0 && disk > 0, "missing hardware IRQ");
}

static void
test_wrap(void)
{
  printf("dmesgtest: testing ring buffer wrap\n");
  // spam getpid to overwrite journal twice (each getpid string consumes 16 bytes minimum)
  int self = getpid();
  logctl(LOG_MASK(LOG_SYSCALL), LOG_FOREVER);
  for(int i = 0; i < DMESG_SIZE / 8; i++)
    getpid();
  logctl(LOG_ALL, 0);
  int n = snapshot();
  check(n > DMESG_SIZE - 128, "full ring retains recent data");

  // expect getpid calls and then one logctl call that turns off logging
  char *pos = buf;
  int count = 0;
  while(*pos){
    uint tick;
    char *s = nextline(&pos, &tick);
    check(take(&s, "syscall pid=") && number(&s) == self, "wrapped pid");
    check(strcmp(s, *pos ? " name=dmesgtest call=getpid" :
                           " name=dmesgtest call=logctl") == 0, "wrapped record");
    count++;
  }
  check(count > 1, "wrapped record count");
}

int
main(void)
{
  logctl(LOG_ALL, 0);
  test_read();
  test_timeout();
  test_processes();
  test_irq();
  test_wrap();
  printf("dmesgtest: PASS\n");
  exit(0);
}
