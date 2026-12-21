int main(void) {
  int total = 0;
  for (int i = 0; i < 4; ++i) {
    switch (i) {
    case 0:
      continue;
    case 1:
      switch (i) {
      case 1:
        total += 2;
        break;
      default:
        return 1;
      }
      total += 3;
      break;
    case 2: {
      int j = 0;
      while (j < 5) {
        ++j;
        if (j == 2)
          break;
        total += 4;
      }
      break;
    }
    default:
      total += 1;
    }
    total += 10;
  }
  if (total != 40)
    return 2;
  int n = 0;
  while (n < 3) {
    switch (++n) {
    case 2:
      switch (n) {
      default:
        continue;
      }
    }
    ++total;
  }
  return total != 42;
}
