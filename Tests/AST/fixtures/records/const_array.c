struct Item { int values[4]; };
void write(const struct Item *item) { item->values[0] = 9; }
