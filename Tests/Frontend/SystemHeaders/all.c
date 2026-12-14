#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <limits.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
  size_t len = strlen("Tensorium");
  uint32_t n = UINT32_C(42);
  bool valid = len == 9;
  char *copy = malloc(len + 1);
  if (copy == NULL)
    return EXIT_FAILURE;
  strcpy(copy, "Tensorium");
  assert(strcmp(copy, "Tensorium") == 0);
  printf("%s %zu %u %d %d\n", copy, len, n, INT_MAX, CHAR_BIT);
  free(copy);
  return valid ? EXIT_SUCCESS : EXIT_FAILURE;
}
