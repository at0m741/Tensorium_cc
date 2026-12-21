int run(int x) {
  int result = 0;
  switch (x++) {
  case -1:
    result = 2;
    break;
  default:
    result = 5;
  case 1 + 1:
    result += 3;
  case sizeof(int):
    result += 10;
    break;
  case 6:
    ;
  }
  return 100 * x + result;
}

int main(void) {
  if (run(-1) != 2 || run(0) != 118 || run(2) != 313 || run(4) != 510 ||
      run(6) != 700)
    return 1;
  int x = 0;
  switch (++x) {}
  switch (x) case 0: return 2;
  switch (x) default: ++x;
  return x != 2;
}
