int main(void) {
  int i = 0;
  int sum = 0;
  while (i < 6 && (i ? 1 : 1)) {
    sum += (i % 2 ? i : 0);
    i++;
  }
  if (sum != 9 || i != 6)
    return 1;
  sum = 0;
  for (int j = 0; j < 5 && j < 8; j += (j < 2 ? 1 : 2)) {
    if (j == 1)
      continue;
    sum += j;
  }
  if (sum != 6)
    return 2;
  return 0;
}
