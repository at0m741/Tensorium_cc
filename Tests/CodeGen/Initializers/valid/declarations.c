extern int inherited[8];
int inherited[] = {1, 2};
extern int inferred[];
extern int inferred[];
int inferred[] = {3, 4, 5};
typedef int Values[];
Values short_values = {1};
Values long_values = {1, 2, 3};
int main(void) {
  Values local_short = {1};
  Values local_long = {1, 2, 3};
  int scalar_braces[] = {{1}, {2}, 3};
  if (sizeof(inherited) != 8 * sizeof(int) || inherited[7] != 0)
    return 1;
  if (sizeof(inferred) != 3 * sizeof(int) || inferred[2] != 5)
    return 2;
  if (sizeof(short_values) != sizeof(int) ||
      sizeof(long_values) != 3 * sizeof(int))
    return 3;
  if (sizeof(local_short) != sizeof(int) ||
      sizeof(local_long) != 3 * sizeof(int))
    return 4;
  if (scalar_braces[0] != 1 || scalar_braces[1] != 2 || scalar_braces[2] != 3)
    return 5;
  return 0;
}
