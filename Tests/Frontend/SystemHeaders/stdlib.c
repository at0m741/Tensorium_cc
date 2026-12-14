#include <stdlib.h>

int main(void) {
  int *values = calloc(2, sizeof(int));
  if (values == NULL)
    return EXIT_FAILURE;
  int result = values[0] + values[1] + abs(-3);
  free(values);
  return result == 3 ? EXIT_SUCCESS : EXIT_FAILURE;
}
