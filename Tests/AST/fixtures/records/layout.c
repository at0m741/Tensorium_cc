struct Numeric {
    char first;
    long long integer;
    double real;
    long double wide;
    char last;
};

struct Node {
    char tag;
    int data;
    struct Node *next;
};

union Payload {
    char bytes[9];
    int number;
};

struct Batch {
    char tag;
    const struct Node nodes[2];
    union Payload payload;
};
