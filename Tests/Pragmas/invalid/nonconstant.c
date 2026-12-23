void f(int n) {
#pragma tensorium loop vectorize(width=n)
  for (;;) break;
}
