int check_values(int tag, ...);
int check_floating(int tag, ...);
int check_named_stack(int a, int b, int c, int d, int e, int f, int g, int h,
                      int i, ...);
int check_zero(int tag, ...);
void record_value(int tag, ...);
int read_record(void);
int *return_pointer(int tag, ...);
int sequence;
int next(void) {
  sequence++;
  return sequence;
}
int main(void) {
  signed char small = -3;
  unsigned char byte = 255;
  short narrow = -1234;
  unsigned short positive = 65535;
  int object = 17;
  void *opaque = &object;
  char text[] = "bytes";
  if (check_values(42, small, byte, narrow, positive, 4294967295U, -123L, 456UL,
                   -1234567890123LL, 1ULL << 63, &object, opaque, text))
    return 1;
  signed char negative = -7;
  if (check_named_stack(1, 2, 3, 4, 5, 6, 7, 8, 9, negative, 1234567890123LL))
    return 2;
  if (check_zero(19))
    return 3;
  record_value(0, next());
  if (sequence != 1 || read_record() != 1)
    return 4;
  int *pointer = return_pointer(0, &object);
  if (pointer != &object || *pointer != 17)
    return 5;
  if (0 && return_pointer(0, &object))
    return 6;
  float fraction = 0.1f;
  double precise = 1.0000000000000002;
  if (check_floating(7, fraction, negative, precise, &object, 1.5f, 2.5,
                     3.5f, 4.5, 5.5f, 6.5, 7.5f, 8.5, 1234567890123LL))
    return 7;
  return 0;
}
