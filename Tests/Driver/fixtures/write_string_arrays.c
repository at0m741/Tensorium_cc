long write(int fd, const void *buffer, unsigned long size);
char global_message[] = "Hi\n";
int main(void) {
  char local[] = "hi\n";
  char padded[8] = "Hi\n";
  char exact[3] = "Hi\n";
  local[0] = 'H';
  if (padded[7] != 0)
    return 1;
  if (write(1, global_message, 3UL) != 3)
    return 2;
  if (write(1, local, 3UL) != 3)
    return 3;
  if (write(1, padded, 3UL) != 3)
    return 4;
  if (write(1, exact, 3UL) != 3)
    return 5;
  return 0;
}
