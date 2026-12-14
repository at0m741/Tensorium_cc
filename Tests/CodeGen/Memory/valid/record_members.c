struct Item {
  char tag;
  int value;
};
union Payload {
  unsigned char bytes[9];
  int number;
};
struct Batch {
  struct Item items[2];
  union Payload payload;
};
static struct Batch batch;

int read_value(const struct Item *p) { return p->value; }

int main(void) {
  if (batch.items[1].value != 0)
    return 1;
  struct Item *p = batch.items;
  p->value = 40;
  p->tag = 'a';
  p++->value += 2;
  if (p != &batch.items[1] || read_value(&batch.items[0]) != 42)
    return 2;
  *p = batch.items[0];
  int *slot = &p->value;
  (*slot)++;
  if (batch.items[1].value != 43 || p->tag != 'a')
    return 3;
  union Payload *u = &batch.payload;
  u->number = 123;
  if (batch.payload.number != 123)
    return 4;
  u->bytes[8] = 9;
  if (batch.payload.bytes[8] != 9)
    return 5;
  {
    struct Item { int other; };
    struct Item local;
    local.other = 5;
    if (local.other + p->value != 48)
      return 6;
  }
  return 0;
}
