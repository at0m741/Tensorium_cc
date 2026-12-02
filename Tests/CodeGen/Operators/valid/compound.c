int calls;
int rhs_calls;
int value = 101;
int *slot(void) {
  calls++;
  return &value;
}
int operand(void) {
  rhs_calls++;
  return 3;
}
int main(void) {
  *slot() /= operand();
  if (value != 33)
    return 1;
  *slot() %= 10;
  *slot() <<= 2;
  *slot() >>= 1;
  *slot() |= 8;
  *slot() &= 11;
  *slot() ^= 3;
  if (value != 9 || calls != 7 || rhs_calls != 1)
    return 2;
  *slot() <<= (1 && operand());
  if (value != 18 || calls != 8 || rhs_calls != 2)
    return 3;
  int array[2];
  array[0] = 16;
  array[1] = 7;
  int *pointer = array;
  *pointer++ >>= 2;
  *pointer++ ^= 15;
  if (array[0] != 4 || array[1] != 8 || pointer != array + 2)
    return 4;
  short small = -17;
  small %= 5;
  unsigned char byte = 128;
  byte >>= 1;
  int shifted = 1;
  long count = 3;
  shifted <<= count;
  if (small != -2 || byte != 64 || shifted != 8)
    return 5;
  int mixed = -1;
  if ((mixed /= 2U) != 2147483647 || mixed != 2147483647)
    return 6;
  int negative = -8;
  negative >>= 1U;
  if (negative != -4)
    return 7;
  unsigned char narrow = 250;
  if ((narrow += 10) != 4 || narrow != 4)
    return 8;
  return 0;
}
