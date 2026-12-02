const char *message = "Hello";
static const char *empty = "";
char *tail = "A\0B" + 2;
char *end = "end" + 4;
void *erased = "void";
const char *const fixed = "fixed";
char (*whole)[6] = &"Hello";
char (*whole_end)[6] = &"Hello" + 1;
int read_message(void) { return message[0] + empty[0]; }
