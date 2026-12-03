int calls;
int next(void) {
  calls++;
  return calls;
}
int main(void) {
  int sum = 0;
  for (int i = 0; i < 10; i++) {
    int data[4096] = {next(), i};
    if (data[4095] != 0 || data[0] != i + 1 || data[1] != i)
      return 1;
    data[4095] = 99;
    if (i % 2)
      continue;
    sum += data[0];
  }
  if (calls != 10 || sum != 25)
    return 2;
  int i = 0;
  while (i < 3) {
    int reset[16] = {i, 7};
    if (reset[15] != 0)
      return 3;
    reset[15] = 5;
    i++;
  }
  return 0;
}
