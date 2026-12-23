void f(void) {
#pragma tensorium loop vectorize(width=4)
#pragma tensorium loop analyze
#pragma tensorium loop vectorize(width=8)
  for (;;) break;
}
