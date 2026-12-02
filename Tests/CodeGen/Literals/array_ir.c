extern char inherited[8];
char inherited[] = "Hi";
extern char inferred[];
extern char inferred[];
char inferred[] = "Hi";
char message[] = "Hello";
char exact[5] = "Hello";
const char readonly[] = "fixed";
unsigned char high[4] = "\377";
typedef char Text[];
Text short_text = "A";
Text long_text = "Hello";
int local_copy(void) {
  char first[16] = "Hi";
  char second[16] = "Hi";
  first[0] = 'x';
  return first[0] + second[0];
}
int loop_copy(int count) {
  for (int i = 0; i < count; i++) {
    char text[16] = "Hi";
    text[0] = 'x';
  }
  return 0;
}
int exact_copy(void) {
  char exact[5] = "Hello";
  return exact[4];
}
int large_copy(void) {
  char buffer[4096] = "Hi";
  return buffer[4095];
}
