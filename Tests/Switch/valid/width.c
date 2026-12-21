int wide(unsigned long long x) {
  switch (x) {
  case -1: return 1;
  case 0x100000001ULL: return 2;
  case 1: return 3;
  case 0x8000000000000001ULL: return 4;
  default: return 0;
  }
}

int negative_only(int x) {
  switch (x) {
  case -3: return 5;
  default: return 0;
  }
}

int narrow(int x) {
  unsigned char byte = (unsigned char)x;
  switch (byte) {
  case -1: return 1;
  case 255: return 2;
  default: return 0;
  }
}

int main(void) {
  if (wide(0xffffffffffffffffULL) != 1 || wide(0x100000001ULL) != 2)
    return 1;
  if (wide(1) != 3 || wide(0) != 0)
    return 2;
  if (wide(0x8000000000000001ULL) != 4 || wide(0x7fffffffffffffffULL) != 0)
    return 3;
  if (negative_only(-3) != 5 || negative_only(0) != 0)
    return 4;
  return narrow(255) != 2 || narrow(0) != 0;
}
