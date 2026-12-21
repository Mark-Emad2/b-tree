#include "Insert.h"
#include "FileManager.h"
#include <algorithm>
#include <stdexcept>
#include <utility>
#include <vector>

using namespace std;

namespace
{
    using Pair = pair<int, int>;

    int pairCount(const Node& node)
    {
        int count = 0;
        while (count < ORDER && node.values[1 + count * 2] != -1)
        {
            ++count;
        }
        return count;
    }

    vector<Pair> pairsFrom(const Node& node)
    {
        vector<Pair> pairs;
        for (int pair = 0; pair < pairCount(node); ++pair)
        {
            pairs.emplace_back(node.values[1 + pair * 2], node.values[2 + pair * 2]);
        }
        return pairs;
    }

    void setPairs(Node& node, const vector<Pair>& pairs)
    {
        for (int i = 1; i < NODE_INTS; ++i)
        {
            node.values[i] = -1;
        }
        for (size_t pair = 0; pair < pairs.size(); ++pair)
        {
            node.values[1 + pair * 2] = pairs[pair].first;
            node.values[2 + pair * 2] = pairs[pair].second;
        }
    }

    Node makeNode(int status, const vector<Pair>& pairs)
    {
        Node node{};
        for (int& value : node.values)
        {
            value = -1;
        }
        node.values[0] = status;
        setPairs(node, pairs);
        return node;
    }

    Node loadNode(const string& filename, int index)
    {
        Node node{};
        if (!readNode(filename, index, node))
        {
            throw runtime_error("Unable to read index node.");
        }
        return node;
    }

    void storeNode(const string& filename, int index, const Node& node)
    {
        if (!writeNode(filename, index, node))
        {
            throw runtime_error("Unable to write index node.");
        }
    }

    int subtreeMaximum(const string& filename, int index)
    {
        const Node node = loadNode(filename, index);
        const int count = pairCount(node);
        return count == 0 ? -1 : node.values[1 + (count - 1) * 2];
    }

    void refreshAncestors(const string& filename, const vector<int>& path, int lastParent)
    {
        for (int depth = lastParent; depth >= 0; --depth)
        {
            Node parent = loadNode(filename, path[depth]);
            vector<Pair> pairs = pairsFrom(parent);
            for (Pair& pair : pairs)
            {
                pair.first = subtreeMaximum(filename, pair.second);
            }
            setPairs(parent, pairs);
            storeNode(filename, path[depth], parent);
        }
    }

    int freeNodeCount(const string& filename)
    {
        const Node head = loadNode(filename, 0);
        int index = head.values[1];
        int count = 0;
        while (index != -1)
        {
            if (++count > 1000000)
            {
                throw runtime_error("The free-node list contains a cycle.");
            }
            const Node node = loadNode(filename, index);
            if (node.values[0] != -1)
            {
                throw runtime_error("The free-node list references an allocated node.");
            }
            index = node.values[1];
        }
        return count;
    }

    int findChildPair(const Node& parent, int childIndex)
    {
        for (int pair = 0; pair < pairCount(parent); ++pair)
        {
            if (parent.values[2 + pair * 2] == childIndex)
            {
                return pair;
            }
        }
        return -1;
    }

    void insertPair(vector<Pair>& pairs, size_t position, Pair pair)
    {
        pairs.insert(pairs.begin() + static_cast<ptrdiff_t>(position), pair);
    }

    int insertedLeafIndex(int key, int leftIndex, int rightIndex,
                          const vector<Pair>& left, const vector<Pair>& right)
    {
        for (const Pair& entry : left)
        {
            if (entry.first == key)
            {
                return leftIndex;
            }
        }
        for (const Pair& entry : right)
        {
            if (entry.first == key)
            {
                return rightIndex;
            }
        }
        return -1;
    }
}

int InsertNewRecordAtIndex(string filename, int Key, int ByteOffset)
{
    if (Key < 0)
    {
        return -1;   // -1 is the "empty slot" marker inside the file
    }

    vector<int> path;
    int currentIndex = 1;
    Node current = loadNode(filename, currentIndex);

    if (current.values[0] == -1)
    {
        // The first insertion takes node 1 from the free list (node 0 then points to node 2).
        if (allocateFreeNode(filename) != 1)
        {
            return -1;
        }
        current.values[0] = 0;
        setPairs(current, {{Key, ByteOffset}});
        storeNode(filename, currentIndex, current);
        return currentIndex;
    }

    path.push_back(currentIndex);
    while (current.values[0] == 1)
    {
        const int count = pairCount(current);
        if (count == 0)
        {
            return -1;
        }
        int selected = count - 1;
        for (int pair = 0; pair < count; ++pair)
        {
            if (Key <= current.values[1 + pair * 2])
            {
                selected = pair;
                break;
            }
        }
        currentIndex = current.values[2 + selected * 2];
        path.push_back(currentIndex);
        current = loadNode(filename, currentIndex);
    }

    if (current.values[0] != 0)
    {
        return -1;
    }

    vector<Pair> entries = pairsFrom(current);
    const auto position = lower_bound(entries.begin(), entries.end(), Key,
        [](const Pair& entry, int key) { return entry.first < key; });
    if (position != entries.end() && position->first == Key)
    {
        return -1;
    }
    entries.insert(position, Pair{Key, ByteOffset});

    if (entries.size() <= ORDER)
    {
        storeNode(filename, currentIndex, makeNode(0, entries));
        refreshAncestors(filename, path, static_cast<int>(path.size()) - 2);
        return currentIndex;
    }

    if (path.size() >= 2)
    {
        const int parentIndex = path[path.size() - 2];
        const Node parent = loadNode(filename, parentIndex);
        const int childPosition = findChildPair(parent, currentIndex);
        const vector<Pair> parentPairs = pairsFrom(parent);

        for (int direction = -1; direction <= 1; direction += 2)
        {
            const int siblingPosition = childPosition + direction;
            if (siblingPosition < 0 || siblingPosition >= static_cast<int>(parentPairs.size()))
            {
                continue;
            }

            const int siblingIndex = parentPairs[siblingPosition].second;
            const Node sibling = loadNode(filename, siblingIndex);
            if (sibling.values[0] != 0 || pairCount(sibling) >= ORDER)
            {
                continue;
            }

            // Merge both sorted leaves and rebalance them without allocating a node.
            vector<Pair> combined = pairsFrom(sibling);
            combined.insert(combined.end(), entries.begin(), entries.end());
            sort(combined.begin(), combined.end(),
                [](const Pair& left, const Pair& right) { return left.first < right.first; });

            const size_t leftCount = combined.size() / 2;
            vector<Pair> left(combined.begin(), combined.begin() + static_cast<ptrdiff_t>(leftCount));
            vector<Pair> right(combined.begin() + static_cast<ptrdiff_t>(leftCount), combined.end());

            if (siblingPosition < childPosition)
            {
                storeNode(filename, siblingIndex, makeNode(0, left));
                storeNode(filename, currentIndex, makeNode(0, right));
            }
            else
            {
                storeNode(filename, currentIndex, makeNode(0, left));
                storeNode(filename, siblingIndex, makeNode(0, right));
            }
            refreshAncestors(filename, path, static_cast<int>(path.size()) - 2);

            const int leftIndex = siblingPosition < childPosition ? siblingIndex : currentIndex;
            const int rightIndex = siblingPosition < childPosition ? currentIndex : siblingIndex;
            return insertedLeafIndex(Key, leftIndex, rightIndex, left, right);
        }
    }

    int requiredNodes = path.size() == 1 ? 2 : 1;
    for (int depth = static_cast<int>(path.size()) - 2; depth >= 0; --depth)
    {
        const Node ancestor = loadNode(filename, path[depth]);
        if (pairCount(ancestor) < ORDER)
        {
            break;
        }
        requiredNodes += depth == 0 ? 2 : 1;
    }
    if (freeNodeCount(filename) < requiredNodes)
    {
        return -1;
    }

    if (path.size() == 1)
    {
        // Keep the root at node 1 by moving both halves to newly allocated nodes.
        const int leftIndex = allocateFreeNode(filename);
        const int rightIndex = allocateFreeNode(filename);
        if (leftIndex < 0 || rightIndex < 0)
        {
            return -1;
        }
        const size_t split = entries.size() / 2;
        vector<Pair> left(entries.begin(), entries.begin() + static_cast<ptrdiff_t>(split));
        vector<Pair> right(entries.begin() + static_cast<ptrdiff_t>(split), entries.end());
        storeNode(filename, leftIndex, makeNode(0, left));
        storeNode(filename, rightIndex, makeNode(0, right));
        storeNode(filename, 1, makeNode(1, {
            {left.back().first, leftIndex},
            {right.back().first, rightIndex}
        }));
        return insertedLeafIndex(Key, leftIndex, rightIndex, left, right);
    }

    const int newLeafIndex = allocateFreeNode(filename);
    if (newLeafIndex < 0)
    {
        return -1;
    }
    const size_t leafSplit = entries.size() / 2;
    vector<Pair> leftLeaf(entries.begin(), entries.begin() + static_cast<ptrdiff_t>(leafSplit));
    vector<Pair> rightLeaf(entries.begin() + static_cast<ptrdiff_t>(leafSplit), entries.end());
    storeNode(filename, currentIndex, makeNode(0, leftLeaf));
    storeNode(filename, newLeafIndex, makeNode(0, rightLeaf));

    int splitLeftIndex = currentIndex;
    int splitRightIndex = newLeafIndex;
    int splitLeftMaximum = leftLeaf.back().first;
    int splitRightMaximum = rightLeaf.back().first;
    int parentDepth = static_cast<int>(path.size()) - 2;

    while (parentDepth >= 0)
    {
        const int parentIndex = path[parentDepth];
        Node parent = loadNode(filename, parentIndex);
        vector<Pair> parentPairs = pairsFrom(parent);
        const int oldChildPosition = findChildPair(parent, splitLeftIndex);
        if (oldChildPosition < 0)
        {
            throw runtime_error("The parent does not reference the split child.");
        }
        parentPairs[oldChildPosition].first = splitLeftMaximum;
        insertPair(parentPairs, static_cast<size_t>(oldChildPosition + 1),
            Pair{splitRightMaximum, splitRightIndex});

        if (parentPairs.size() <= ORDER)
        {
            storeNode(filename, parentIndex, makeNode(1, parentPairs));
            refreshAncestors(filename, path, parentDepth - 1);
            return insertedLeafIndex(Key, currentIndex, newLeafIndex, leftLeaf, rightLeaf);
        }

        if (parentIndex == 1)
        {
            const int leftInternalIndex = allocateFreeNode(filename);
            const int rightInternalIndex = allocateFreeNode(filename);
            if (leftInternalIndex < 0 || rightInternalIndex < 0)
            {
                return -1;
            }
            const size_t split = parentPairs.size() / 2;
            vector<Pair> left(parentPairs.begin(), parentPairs.begin() + static_cast<ptrdiff_t>(split));
            vector<Pair> right(parentPairs.begin() + static_cast<ptrdiff_t>(split), parentPairs.end());
            storeNode(filename, leftInternalIndex, makeNode(1, left));
            storeNode(filename, rightInternalIndex, makeNode(1, right));
            storeNode(filename, 1, makeNode(1, {
                {left.back().first, leftInternalIndex},
                {right.back().first, rightInternalIndex}
            }));
            return insertedLeafIndex(Key, currentIndex, newLeafIndex, leftLeaf, rightLeaf);
        }

        const int rightInternalIndex = allocateFreeNode(filename);
        if (rightInternalIndex < 0)
        {
            return -1;
        }
        const size_t split = parentPairs.size() / 2;
        vector<Pair> left(parentPairs.begin(), parentPairs.begin() + static_cast<ptrdiff_t>(split));
        vector<Pair> right(parentPairs.begin() + static_cast<ptrdiff_t>(split), parentPairs.end());
        storeNode(filename, parentIndex, makeNode(1, left));
        storeNode(filename, rightInternalIndex, makeNode(1, right));

        splitLeftIndex = parentIndex;
        splitRightIndex = rightInternalIndex;
        splitLeftMaximum = left.back().first;
        splitRightMaximum = right.back().first;
        --parentDepth;
    }

    throw runtime_error("Index split propagation ended without reaching the root.");
}
