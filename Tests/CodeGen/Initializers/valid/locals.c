int calls_a;
int calls_b;
int first(void) {
  calls_a++;
  return 7;
}
int second(void) {
  calls_b++;
  return 9;
}
int update(int value) {
  int data[] = {(value = 7), 2};
  return value + data[0] + data[1];
}
int main(void) {
  int values[] = {first(), second(), (1 ? 3 : 4)};
  int padded[8] = {values[0], values[1]};
  int scalar = {42};
  int known[4] = {sizeof(known)};
  int *pointer = {values};
  unsigned char narrow[] = {257, -1};
  const int readonly[] = {3, 4};
  if (calls_a != 1 || calls_b != 1 || values[0] != 7 || values[1] != 9 ||
      values[2] != 3)
    return 1;
  if (sizeof(values) != 3 * sizeof(int) || padded[2] != 0 || padded[7] != 0)
    return 2;
  if (scalar != 42 || pointer != values || narrow[0] != 1 || narrow[1] != 255 ||
      readonly[1] != 4 || known[0] != 4 * sizeof(int))
    return 3;
  values[0] = 11;
  if (pointer[0] != 11 || padded[0] != 7 || update(0) != 16)
    return 4;
  return 0;
}
