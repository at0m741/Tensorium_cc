unsigned int words[2];
unsigned char *first = (unsigned char *)words;
unsigned char *second_byte = (unsigned char *)&words[1] + 1;
unsigned char *previous = (unsigned char *)&words + sizeof(words[0]) - 1;
unsigned char *end = (unsigned char *)&words + sizeof(words);
unsigned char *nothing = (unsigned char *)(int *)0;
const char *literal = (const char *)"hello" + 1;

int main(void) {
  if ((unsigned int *)first != words || nothing || *literal != 'e')
    return 1;
  unsigned char *second = (unsigned char *)&words[1];
  if (second_byte != second + 1 || previous != first + sizeof(words[0]) - 1)
    return 2;
  if (end != (unsigned char *)&words + sizeof(words))
    return 3;
  *second_byte = 9;
  if (second[1] != 9 || words[0] != 0 || words[1] == 0)
    return 4;
  return 0;
}
