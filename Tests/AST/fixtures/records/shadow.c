struct Item { int value; };
void update(struct Item *outer) {
    struct Item { int value; } local;
    outer = &local;
}
