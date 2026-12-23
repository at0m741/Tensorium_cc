void f(void) {
#pragma tensorium loop vectorize(width=8 / 0)
  for (;;) break;
}
