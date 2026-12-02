long write(int fd, const void *buffer, unsigned long size);
const char *message = "Hi\n";
static const char *slice = "xHi\ny" + 1;
int main(void) {
  if (write(1, message, 3UL) != 3)
    return 1;
  if (write(1, slice, 3UL) != 3)
    return 2;
  return 0;
}
