#include "Search.h"
#include "FileManager.h"
#include <stdexcept>
using namespace std;

int SearchARecord(string filename, int RecordID)
{
    int nodeIndex = 1;
    Node node{};
    if (!readNode(filename, nodeIndex, node))
    {
        throw runtime_error("Unable to read the index root.");
    }

    while (node.values[0] == 1)
    {
        const int count = [&node]()
        {
            int pairs = 0;
            while (pairs < ORDER && node.values[1 + pairs * 2] != -1)
            {
                ++pairs;
            }
            return pairs;
        }();
        if (count == 0)
        {
            return -1;
        }

        int selected = count - 1;
        for (int pair = 0; pair < count; ++pair)
        {
            if (RecordID <= node.values[1 + pair * 2])
            {
                selected = pair;
                break;
            }
        }

        nodeIndex = node.values[2 + selected * 2];
        if (nodeIndex < 0 || !readNode(filename, nodeIndex, node))
        {
            throw runtime_error("Unable to follow an index child reference.");
        }
    }

    if (node.values[0] != 0)
    {
        return -1;
    }

    for (int pair = 0; pair < ORDER; ++pair)
    {
        const int key = node.values[1 + pair * 2];
        if (key == -1)
        {
            break;
        }
        if (key == RecordID)
        {
            return node.values[2 + pair * 2];
        }
    }
    return -1;
}
