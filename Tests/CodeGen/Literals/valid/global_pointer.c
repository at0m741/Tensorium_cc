const char *message = "Hello\n";
static const char *empty = "";
char *rebound = "Start";
const char *const fixed = "fixed";
char *tail = "Hello" + 2;
char *terminator = &"Hello"[5];
char *end = "Hello" + 6;
const void *erased = "A\0B" + 2;
char (*whole)[6] = &"Hello";
char (*whole_end)[6] = &"Hello" + 1;
extern const char *forward;
const char *forward = "Later";
int main(void) {
  if (message[0] != 'H' || message[5] != '\n' || message[6] != 0)
    return 1;
  if (empty[0] != 0 || fixed[0] != 'f' || tail[0] != 'l' || terminator[0] != 0)
    return 2;
  if (end[-1] != 0 || (*whole)[4] != 'o' || (*(whole_end - 1))[0] != 'H')
    return 3;
  const char *bytes = erased;
  if (bytes[0] != 'B' || bytes[1] != 0 || forward[0] != 'L')
    return 4;
  rebound = "Changed";
  if (rebound[0] != 'C')
    return 5;
  return 0;
}
