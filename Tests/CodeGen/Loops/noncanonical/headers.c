int limit(void);
int global_limit;

void missing_init(int i) {
  for (; i < 8; ++i) {}
}

void missing_value(void) {
  for (int i; i < 8; ++i) {}
}

void call_initializer(void) {
  for (int i = limit(); i < 8; ++i) {}
}

void external_counter(int i) {
  for (i = 0; i < 8; ++i) {}
}

void multiple_decls(void) {
  for (int i = 0, j = 0; i < 8; ++i) {}
}

void missing_condition(void) {
  for (int i = 0;; ++i) {}
}

void missing_increment(void) {
  for (int i = 0; i < 8;) {}
}

void inclusive(void) {
  for (int i = 0; i <= 8; ++i) {}
}

void descending(void) {
  for (int i = 8; i > 0; --i) {}
}

void wrong_counter(int j) {
  for (int i = 0; i < 8; ++j) {}
}

void wrong_condition(int j) {
  for (int i = 0; j < 8; ++i) {}
}

void zero_step(void) {
  for (int i = 0; i < 8; i += 0) {}
}

void negative_step(void) {
  for (int i = 0; i < 8; i += -2) {}
}

void variable_step(int step) {
  for (int i = 0; i < 8; i += step) {}
}

void nonlinear(void) {
  for (int i = 1; i < 8; i = i * 2) {}
}

void volatile_counter(void) {
  for (volatile int i = 0; i < 8; ++i) {}
}

void promoted_counter(void) {
  for (short i = 0; i < 8; ++i) {}
}

void mixed_comparison(unsigned n) {
  for (int i = -1; i < n; ++i) {}
}

void mixed_update(void) {
  for (int i = 0; i < 8; i += 1.5) {}
}

void global_bound(void) {
  for (int i = 0; i < global_limit; ++i) {}
}

void volatile_bound(volatile int n) {
  for (int i = 0; i < n; ++i) {}
}

void call_bound(void) {
  for (int i = 0; i < limit(); ++i) {}
}

void dependent_bound(void) {
  for (int i = 0; i < i + 8; ++i) {}
}

void side_effect(int n) {
  for (int i = 0; i < n--; ++i) {}
}

void signed_overflow(void) {
  for (int i = 0; i < 2147483647; i += 2) {}
}

void unsigned_wrap(void) {
  for (unsigned i = 0; i < 4294967295U; i += 2) {}
}

void dynamic_wrap(unsigned n) {
  for (unsigned i = 0; i < n; i += 2) {}
}
