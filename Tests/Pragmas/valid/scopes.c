enum { WIDTH = 4 };

int main(void) {
  int sum = 0;
#if 0
#pragma tensorium loop unknown
#endif
#pragma tensorium loop preserve
#pragma tensorium loop vectorize(width = WIDTH)
  for (int WIDTH = 0; WIDTH < 3; ++WIDTH) {
#pragma tensorium loop analyze
#pragma tensorium loop vectorize
    for (int j = 0; j < 2; ++j)
      sum += WIDTH + j;
  }
  for (int k = 0; k < 2; ++k)
    sum += k;
  return sum != 10;
}
