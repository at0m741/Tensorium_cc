struct Item {
    char tag;
    int number;
    char name[5];
};

union Value {
    int number;
    char bytes[9];
};

typedef struct {
    struct Item items[2];
    union Value value;
} Batch;

unsigned long total = sizeof(Batch) + sizeof(struct Item);
int sizes[] = {sizeof(struct Item), sizeof(union Value), sizeof(Batch)};

int main(void) {
    if (total != 60 || sizes[0] != 16 || sizes[1] != 12 || sizes[2] != 44)
        return 1;
    struct Item { char name[100]; };
    if (sizeof(struct Item) != 100 || sizeof(Batch) != 44)
        return 2;
    int i = 0;
    if (sizeof(i++) != 4 || i != 0)
        return 3;
    return 0;
}
