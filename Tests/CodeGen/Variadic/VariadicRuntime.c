#include <stdarg.h>

int check_floating(int tag, ...) {
  va_list args;
  va_start(args, tag);
  int failed = tag != 7;
  // The float must round to binary32 before widening. The double must not.
  failed |= va_arg(args, double) != (double)0.1f;
  failed |= va_arg(args, int) != -7;
  failed |= va_arg(args, double) != 1.0000000000000002;
  int *object = va_arg(args, int *);
  failed |= object == 0 || *object != 17;
  for (int i = 1; i <= 8; ++i)
    failed |= va_arg(args, double) != i + 0.5;
  failed |= va_arg(args, long long) != 1234567890123LL;
  va_end(args);
  return failed;
}

int check_values(int tag, ...) {
  va_list args;
  va_start(args, tag);
  int failed = tag != 42;
  failed |= va_arg(args, int) != -3;
  failed |= va_arg(args, int) != 255;
  failed |= va_arg(args, int) != -1234;
  failed |= va_arg(args, int) != 65535;
  failed |= va_arg(args, unsigned) != 4294967295U;
  failed |= va_arg(args, long) != -123L;
  failed |= va_arg(args, unsigned long) != 456UL;
  failed |= va_arg(args, long long) != -1234567890123LL;
  failed |= va_arg(args, unsigned long long) != (1ULL << 63);
  int *object = va_arg(args, int *);
  void *opaque = va_arg(args, void *);
  char *text = va_arg(args, char *);
  failed |= object == 0 || *object != 17 || opaque != object;
  failed |= text[0] != 'b' || text[5] != 0;
  va_end(args);
  return failed;
}
int check_named_stack(int a, int b, int c, int d, int e, int f, int g, int h,
                      int i, ...) {
  va_list args;
  va_start(args, i);
  int failed = a + b + c + d + e + f + g + h + i != 45;
  failed |= va_arg(args, int) != -7;
  failed |= va_arg(args, long long) != 1234567890123LL;
  va_end(args);
  return failed;
}
int check_zero(int tag, ...) { return tag != 19; }
static int recorded;
void record_value(int tag, ...) {
  va_list args;
  va_start(args, tag);
  recorded = va_arg(args, int);
  va_end(args);
}
int read_record(void) { return recorded; }
int *return_pointer(int tag, ...) {
  va_list args;
  va_start(args, tag);
  int *pointer = va_arg(args, int *);
  va_end(args);
  return pointer;
}
