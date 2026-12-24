enum { VECTOR_WIDTH = 16 };

int main(void) {
  int a[64];

#pragma tensorium loop analyze
#pragma tensorium loop vectorize(width = VECTOR_WIDTH * 2)
  for (int i = 0; i < 64; ++i)
    a[i] = i;

  return a[0];
}
