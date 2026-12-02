extern char inherited[8];
char inherited[] = "Hi";
extern char inferred[];
extern char inferred[];
char inferred[] = "Hi";
char earlier[];
extern char earlier[];
char earlier[] = "Hello";
typedef char Text[];
Text short_text = "A";
Text long_text = "Hello";
char defaulted[];
extern char defaulted[];
int main(void) {
  Text local_short = "A";
  Text local_long = "Hello";
  if (sizeof(inherited) != 8 || inherited[7] != 0)
    return 1;
  if (sizeof(inferred) != 3 || inferred[2] != 0 || sizeof(earlier) != 6)
    return 2;
  if (sizeof(short_text) != 2 || sizeof(long_text) != 6)
    return 3;
  if (sizeof(local_short) != 2 || sizeof(local_long) != 6)
    return 4;
  if (defaulted[0] != 0)
    return 5;
  return 0;
}
