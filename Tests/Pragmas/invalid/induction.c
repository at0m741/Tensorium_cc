void f(void) {
#pragma tensorium loop vectorize(width=i)
  for (int i = 0; i < 8; ++i) {}
}
