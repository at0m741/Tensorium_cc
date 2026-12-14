int identity(int x) { return x + 0; }

int mix(int x, int y, int z) {
  return (x + y) * z - ((x + y) ^ z);
}
