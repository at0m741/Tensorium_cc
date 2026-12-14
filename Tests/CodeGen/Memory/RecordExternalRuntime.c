union Payload { char bytes[13]; long long number; };
struct Message {
  char tag;
  union Payload data;
  int length;
};

int inspect(struct Message *messages, unsigned long stride) {
  if (sizeof(struct Message) != stride ||
      messages[0].tag != 'a' || messages[0].data.bytes[12] != 'z' ||
      messages[1].data.number != 42 || messages[1].length != 12)
    return 1;
  messages[1].data.number++;
  messages[0].length = 9;
  return 0;
}
