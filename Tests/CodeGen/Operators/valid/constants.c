int quotient = -17 / 5;
int remainder = -17 % 5;
unsigned mask = (~0U >> 28) ^ (3U & 1U);
int signed_shift = -9 >> 2;
int lazy_and = 0 && (1 / 0);
int lazy_or = 1 || (1 / 0);
int conditional = 1 ? 7 : (1 / 0);
unsigned long long high = 1ULL << 63;
int values[4];
int *offset = &values[7 % 4];
int main(void) {
  if (quotient != -3 || remainder != -2 || mask != 14 || signed_shift != -3)
    return 1;
  if (lazy_and != 0 || lazy_or != 1 || conditional != 7 || (high >> 63) != 1)
    return 2;
  if (offset != values + 3)
    return 3;
  return 0;
}
