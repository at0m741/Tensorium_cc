int divide(int a, int b) { return a / b; }
int remainder(int a, int b) { return a % b; }
unsigned divide_unsigned(unsigned a, unsigned b) { return a / b; }
long long divide_wide(long long a, long long b) { return a / b; }
int main(void) {
  if (divide(-17, 5) != -3 || divide(17, -5) != -3 || divide(-17, -5) != 3)
    return 1;
  if (remainder(-17, 5) != -2 || remainder(17, -5) != 2)
    return 2;
  if (divide_unsigned(4294967295U, 3) != 1431655765U)
    return 3;
  if (4294967295U % 10U != 5U || -1 / 2U != 2147483647U)
    return 4;
  if (divide_wide(-4294967297LL, 2) != -2147483648LL)
    return 5;
  short value = -17;
  if (value / 5 != -3)
    return 6;
  return 0;
}
