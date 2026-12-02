const char *external_message = "Hello";
char external_buffer[] = "Buffer";
const char *external_tail = "A\0BC" + 2;
static const char *internal_message = "private";
const char *get_internal(void) { return internal_message; }
