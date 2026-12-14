struct Item;
struct Item { int value; };

int read(struct Item *item) {
    return item->value;
}

int read_const(const struct Item *item) {
    return item->value;
}

int read_local(void) {
    struct Item item;
    item.value = 9;
    return item.value;
}
