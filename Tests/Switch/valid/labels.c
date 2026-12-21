int visits;

int dispatch(int x) {
  switch (x) {
    int temp = ++visits;
  case 0:
    temp = 4;
    break;
  case 1:
    temp = 7;
    return temp;
  default:
    return -1;
  }
  return 0;
}

int nested(int x) {
  int sum = 0;
  switch (x) {
    if (0) {
    case 1:
      sum += 2;
    }
    break;
  case 2:
    return 5;
    while (sum < 3) {
    case 3:
      ++sum;
    }
    break;
  }
  return sum;
}

int bypass(int x) {
  switch (x) {
  case 1:
    ;
    int saved = x + 7;
  case 2:
    if (x == 1)
      return saved;
    return 5;
  default:
    return 0;
  }
}

int main(void) {
  if (bypass(1) != 8 || bypass(2) != 5)
    return 2;
  if (dispatch(0) != 0 || dispatch(1) != 7 || dispatch(2) != -1 || visits)
    return 1;
  return nested(0) != 0 || nested(1) != 2 || nested(2) != 5 || nested(3) != 3;
}
