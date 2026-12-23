void f(void) {
#pragma tensorium loop vectorize(width=0)
  for (;;) break;
}
