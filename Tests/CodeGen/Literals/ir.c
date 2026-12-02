int character(void) { return '\n'; }
char *bytes(void) { return "A\0B"; }
char *empty(void) { return ""; }
char *loop_string(int count) {
  char *pointer = 0;
  for (int i = 0; i < count; i++)
    pointer = "loop";
  return pointer;
}
unsigned long size_only(void) { return sizeof("unused"); }
