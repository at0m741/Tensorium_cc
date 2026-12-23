void f(void) {
#pragma tensorium loop vectorize(width=-4)
  for (;;) break;
}
