int printf(const char *format, ...);
int main(void) {
  printf("%s %d %u %ld %lld\n", "Hello", -7, 4294967295U, -123L,
         1234567890123LL);
  signed char small = -3;
  unsigned char byte = 255;
  short narrow = -1234;
  unsigned short positive = 65535;
  printf("%d %d %d %d\n", small, byte, narrow, positive);
  char text[] = "buffer";
  printf("%s %c %%\n", text, 'A');
  printf("plain\n");
  int count = printf("count\n");
  if (count != 6)
    return 1;
  float x = 3.14f;
  double y = 42.125;
  printf("x = %f\ny = %.3f\n", x, y);
  printf("%d %f %s\n", 42, x, "Tensorium");
  return 0;
}
