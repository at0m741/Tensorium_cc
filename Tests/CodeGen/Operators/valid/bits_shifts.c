int main(void) {
  unsigned high = 2147483648U;
  if ((high >> 31) != 1U || (high << 1) != 0U || (-9 >> 2) != -3)
    return 1;
  if ((1 << 30) != 1073741824 || ((1ULL << 63) >> 63) != 1ULL)
    return 2;
  long count = 3;
  long wide = 64;
  if ((1 << count) != 8 || (wide >> 2) != 16)
    return 3;
  unsigned char byte = 170;
  if (~byte != -171 || ~0U != 4294967295U)
    return 4;
  if ((12 & 10) != 8 || (12 | 10) != 14 || (12 ^ 10) != 6)
    return 5;
  return 0;
}
