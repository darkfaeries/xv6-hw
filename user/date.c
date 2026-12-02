#include "kernel/types.h"
#include "user/user.h"

// високосный год?
static int
leap(int year)
{
  return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
}

static void
digits(char *dst, int width, int value)
{
  while(width > 0){
    dst[--width] = '0' + value % 10;
    value /= 10;
  }
}

int
main(void)
{
  int months[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  uint64 ns = rtc();
  uint64 seconds = ns / 1000000000;
  int days = seconds / 86400;
  int year = 1970;
  int month = 0;

  while(days >= 365 + leap(year)){
    days -= 365 + leap(year);
    year++;
  }
  
  months[1] += leap(year);
  while(days >= months[month]){
    days -= months[month];
    month++;
  }

  char date[] = "0000-00-00 00:00:00.000000000\n";
  digits(date, 4, year);
  digits(date + 5, 2, month + 1);
  digits(date + 8, 2, days + 1);
  digits(date + 11, 2, seconds / 3600 % 24);
  digits(date + 14, 2, seconds / 60 % 60);
  digits(date + 17, 2, seconds % 60);
  digits(date + 20, 9, ns % 1000000000);
  write(1, date, sizeof(date) - 1);
  exit(0);
}
