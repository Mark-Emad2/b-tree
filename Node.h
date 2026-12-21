#ifndef NODE_H
#define NODE_H
constexpr int ORDER = 5;
constexpr int NODE_INTS = 11;
constexpr int NODE_BYTES = NODE_INTS * static_cast<int>(sizeof(int));
static_assert(sizeof(int) == 4, "Index nodes require four-byte integers.");

struct Node
{
    int values[NODE_INTS];
};

#endif