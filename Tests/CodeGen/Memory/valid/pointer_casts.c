char *find_char(const char *s, int c) {
  while (*s && *s != (char)c)
    ++s;
  return *s == (char)c ? (char *)s : 0;
}

void *find_byte(const void *src, int c, unsigned long n) {
  const unsigned char *p = (const unsigned char *)src;
  while (n--) {
    if (*p == (unsigned char)c)
      return (void *)p;
    ++p;
  }
  return 0;
}

struct Box { int value; };

int main(void) {
  char text[] = "cast";
  char *found = find_char(text, 's');
  if (found != text + 2 || find_char(text, 'z') || find_char(text, 0) != text + 4)
    return 1;
  *found = 'r';
  if (text[2] != 'r' || find_byte(text, 'r', 4) != found)
    return 2;

  unsigned int words[2] = {0, 0};
  unsigned int *cursor = words;
  unsigned char *bytes = (unsigned char *)cursor++;
  if (cursor != words + 1 || (unsigned int *)bytes != words)
    return 3;
  bytes[1] = 77;
  if (find_byte(words, 77, sizeof(*words)) != bytes + 1)
    return 4;
  if (*(unsigned int *)bytes != words[0] || words[0] == 0)
    return 5;

  struct Box box;
  box.value = 42;
  int *first = (int *)&box;
  if (*first != 42 || ((struct Box *)first)->value != 42)
    return 6;
  int **slot = (int **)(unsigned char *)&first;
  if (*slot != first || (unsigned char *)(int *)0)
    return 7;
  return 0;
}
