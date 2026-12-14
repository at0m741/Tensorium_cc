union Payload { char bytes[13]; long long number; };
struct Message {
  char tag;
  union Payload data;
  int length;
};

int inspect(struct Message *messages, unsigned long stride);
int main(void) {
  struct Message messages[2];
  messages[0].tag = 'a';
  messages[0].data.bytes[12] = 'z';
  messages[1].data.number = 42;
  messages[1].length = 12;
  if (inspect(messages, sizeof(struct Message)) != 0)
    return 1;
  return messages[1].data.number != 43 || messages[0].length != 9;
}
