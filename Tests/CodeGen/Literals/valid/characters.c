int letter = 'A';
int escaped = '\n' + '\t';
int high = '\xff';
int main(void) {
  if ('A' != 65 || '\n' != 10 || '\0' != 0 || sizeof('A') != sizeof(int))
    return 1;
  if ('\a' != 7 || '\b' != 8 || '\f' != 12 || '\r' != 13 || '\v' != 11)
    return 2;
  if ('\\' != 92 || '\'' != 39 || '\"' != 34 || '\?' != 63)
    return 3;
  if ('\101' != 'A' || '\x41' != 'A' || '\377' != -1 || '\xff' != -1)
    return 4;
  char value = 'A';
  unsigned char byte = '\xff';
  if (value + 1 != 'B' || byte != 255 || letter != 'A' || escaped != 19 ||
      high != -1)
    return 5;
  return 0;
}
