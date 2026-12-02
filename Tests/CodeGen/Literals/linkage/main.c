extern const char *external_message;
extern const char *external_tail;
const char *get_internal(void);
int main(void) {
  if (external_message[0] != 'H' || external_message[5] != 0)
    return 1;
  if (external_tail[0] != 'B' || external_tail[2] != 0)
    return 2;
  if (get_internal()[0] != 'p' || get_internal()[7] != 0)
    return 3;
  return 0;
}
