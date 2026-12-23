void escape(int *p);

void modify(void) {
#pragma tensorium loop vectorize(width = 4)
  for (int i = 0; i < 16; ++i)
    i += 2;
}

void modify_in_index(int *a) {
  for (int i = 0; i < 16; ++i)
    a[i++] = 1;
}

void modify_in_nested_loop(void) {
  for (int i = 0; i < 16; ++i)
    for (int j = 0; j < 2; ++j)
      i = 10;
}

void address_taken(void) {
  for (int i = 0; i < 16; ++i)
    escape(&i);
}

void mutable_bound(int n) {
  for (int i = 0; i < n; ++i)
    --n;
}

void aliased_bound(int n) {
  int *p = &n;
  for (int i = 0; i < n; ++i)
    *p = 3;
}

void early_break(void) {
  for (int i = 0; i < 16; ++i)
    if (i == 6)
      break;
}

void early_continue(void) {
  for (int i = 0; i < 16; ++i)
    if (i == 6)
      continue;
}

void nested_return(void) {
  for (int i = 0; i < 16; ++i)
    while (i)
      return;
}
