enum { LANES = 4 };

void fill(int *a, int first, int end) {
#pragma tensorium loop analyze
#pragma tensorium loop vectorize(width = LANES * 2)
  for (int i = first; i < end; ++i)
    a[i] = i;
}

void update(int *a) {
#pragma tensorium loop preserve
#pragma tensorium loop vectorize
  for (int i = 0; i < 8; i += 2)
    a[i] += 10;

  for (int i = 1; i < 8; i += 2)
    a[i] += 20;
}

int sum_stride(void) {
  int sum = 0;
  for (int i = -3; i < 6; i += 2) {
    sum += i;
    sum += 1;
  }
  return sum;
}

int short_circuit(int n) {
  int count = 0;
  for (int i = 0; i < n; ++i)
    count += (i && 12 / i > 2);
  return count;
}

int conditional(int n) {
  int sum = 0;
  for (int i = 0; i < n; ++i)
    sum += i == 0 ? 1 : 12 / i;
  return sum;
}

int early_exit(int n) {
  int sum = 0;
#pragma tensorium loop vectorize(width = 4)
  for (int i = 0; i < n; ++i) {
    if (i == 3)
      break;
    sum += i;
  }
  return sum;
}

int count_unsigned(unsigned first, unsigned end) {
  int count = 0;
  for (unsigned i = first; i < end; ++i)
    ++count;
  return count;
}

int main(void) {
  int a[8];
  fill(a, 0, 8);
  update(a);
  // Neither an empty nor a reversed range may change the array.
  fill(a, 2, 2);
  fill(a, 6, 2);
  for (int i = 0; i < 8; ++i)
    if (a[i] != i + (i % 2 ? 20 : 10))
      return 1;
  if (sum_stride() != 10)
    return 2;
  if (short_circuit(6) != 4)
    return 3;
  if (conditional(4) != 23)
    return 4;
  if (early_exit(8) != 3)
    return 5;
  // The range crosses the signed 32-bit boundary.
  if (count_unsigned(2147483646U, 2147483650U) != 4)
    return 6;
  return 0;
}
