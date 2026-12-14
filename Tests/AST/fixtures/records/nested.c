typedef struct Node Node;
struct Node {
    struct { int x, y; } point;
    char name[16];
    Node *next;
};
typedef struct { Node nodes[2]; } List;

int update(List *list, const Node *source) {
    Node *first = &list->nodes[0];
    first->next = &list->nodes[1];
    first->next->point.x = source->point.y;
    first->name[0] = 'a';
    return first->next->point.x + first->name[0];
}

void *malloc(unsigned long size);
Node *allocate(void) { return malloc(sizeof(struct Node)); }
