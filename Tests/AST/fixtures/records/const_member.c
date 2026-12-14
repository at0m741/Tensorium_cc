struct Item;
struct Item { int value; };

void write(const struct Item *item) {
    item->value = 9;
}
