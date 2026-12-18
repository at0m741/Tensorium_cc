typedef int Integer, *IntPtr;
Integer start = 3, *base = &start;

int main(void) {
  int i = 9, value = *base, *p = &value, next = ++value, data[] = {1, 2, 3};
  IntPtr alias = p;
  if (*alias != 4 || next != 4 || start != 3)
    return 1;

  int sum = 0;
  for (int i = 0, j = i + 2; i <= j; ++i, --j)
    sum += data[i] + data[j];

  if (i != 9 || sum != 8)
    return 2;
  return 0;
}
