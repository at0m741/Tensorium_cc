enum { BLOCK = 4 };

void kernel(int *a, int *b, int *c) {
#pragma tensorium loop analyze
#pragma tensorium loop vectorize(width = BLOCK * 2)
  for (int i = 0; i < 64; ++i)
    a[i] = b[i] + c[i];
}

void parameters(int *a, int first, int end) {
  for (int i = first; end > i; i++)
    a[i] = i;
}

void local_bound(int *a, int n) {
  int end = n / 2;
  for (int i = 0; i < end; i = 1 + i)
    a[i] = i;
}

void stride(int *a) {
  for (int i = -4; i < BLOCK * 8; i += BLOCK / 2)
    a[i + 4] = i;
}

void long_stride(long *a) {
  for (long i = 1; i < 40; i = i + 3)
    a[i] = i;
}

void target_stride(char *a) {
  for (unsigned long i = 0; i < 128; i += sizeof(long))
    a[i] = 0;
}

void unsigned_bound(unsigned *a, unsigned end) {
  for (unsigned i = 0; i < end; ++i)
    a[i] = i;
}

void empty_range(void) {
  for (int i = 9; i < 3; ++i) {}
}

void negative_bound(void) {
  for (int i = -10; i < -2; i += 2) {}
}

void last_safe_update(void) {
  for (int i = 2147483645; i < 2147483646; i += 2) {}
}

void shadow(int *a) {
  for (int i = 0; i < 16; ++i) {
    int i = 0;
    a[i++] = 1;
  }
}

void nested_break(int *a) {
  for (int i = 0; i < 16; ++i) {
    for (int j = 0; j < 8; ++j) {
      if (j == i)
        break;
      a[j] = i;
    }
  }
}
