void f(void) {
#pragma tensorium loop vectorize(width=2147483647 + 1)
  for (;;) break;
}
