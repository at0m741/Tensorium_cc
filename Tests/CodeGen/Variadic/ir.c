int printf(const char *format, ...);
int printf(const char *format, ...);
void record(int tag, ...);
int *pick(int tag, ...);
int promoted(signed char small, unsigned char byte, short narrow,
             unsigned short positive) {
  return printf("%d %d %d %d", small, byte, narrow, positive);
}
int zero_tail(void) { return printf("plain"); }
void discarded(int value) {
  printf("%d", value);
  record(0, value);
}
int *pointer_result(int *pointer) { return pick(0, pointer); }
int long_value(long value) { return printf("%ld", value); }
int floating_values(float x, double y) { return printf("%f %f", x, y); }
