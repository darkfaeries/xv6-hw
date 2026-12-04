#ifndef XV6_DMESG_H
#define XV6_DMESG_H

// event classes
enum log_class {
  LOG_SYSCALL,
  LOG_IRQ,
  LOG_PROC,
  LOG_EXEC,
  LOG_NCLASS
};

#define LOG_MASK(event) (1 << (event))
#define LOG_ALL         ((1 << LOG_NCLASS) - 1)
#define LOG_FOREVER     (-1)

#endif
