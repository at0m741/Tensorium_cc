#include <stdio.h>

int main(void) {
  FILE *fp = tmpfile();
  if (!fp)
    return 1;
  if (fputs("tensorium\n", fp) == EOF)
    return 2;
  rewind(fp);
  char data[32];
  if (!fgets(data, sizeof data, fp))
    return 3;
  if (fclose(fp))
    return 4;
  fprintf(stdout, "read %s", data);
  printf("%.2f %.3f\n", 1.25f, 42.125);
  return 0;
}
