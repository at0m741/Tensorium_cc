struct Item { int outer; };
typedef struct Item Outer;

int sum(struct Item *item) {
    int total = item->outer;
    {
        struct Item;
        struct Item *p;
        struct Item { int inner; };
        struct Item local;
        Outer copy;
        copy.outer = 1;
        p = &local;
        p->inner = copy.outer;
        total += local.inner;
    }
    {
        union Item { int number; char bytes[4]; } local;
        local.number = 2;
        total += local.number;
    }
    struct Item last;
    last.outer = total;
    return last.outer;
}

int parameter(struct Local { int count; } *p) {
    struct Local local;
    local.count = p->count;
    return local.count;
}
struct Local { int different; };
