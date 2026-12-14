struct Item;
int read(struct Item *item) { return item->value; }
struct Item { int value; };
