#include "FileManager.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace std;

namespace
{
    Node emptyNode(int status)
    {
        Node node{};
        for (int& value : node.values)
        {
            value = -1;
        }
        node.values[0] = status;
        return node;
    }

    streamoff nodeOffset(int nodeIndex)
    {
        return static_cast<streamoff>(nodeIndex) * NODE_BYTES;
    }
}

bool readNode(string filename, int nodeIndex, Node& node)
{
    if (nodeIndex < 0)
    {
        return false;
    }

    ifstream file(filename, ios::binary);
    if (!file)
    {
        return false;
    }

    file.seekg(nodeOffset(nodeIndex));
    file.read(reinterpret_cast<char*>(node.values), NODE_BYTES);
    return file.good();
}

bool writeNode(string filename, int nodeIndex, const Node& node)
{
    if (nodeIndex < 0)
    {
        return false;
    }

    fstream file(filename, ios::binary | ios::in | ios::out);
    if (!file)
    {
        return false;
    }

    file.seekp(nodeOffset(nodeIndex));
    file.write(reinterpret_cast<const char*>(node.values), NODE_BYTES);
    return file.good();
}

int allocateFreeNode(string filename)
{
    Node head{};
    if (!readNode(filename, 0, head))
    {
        return -1;
    }

    const int allocatedIndex = head.values[1];
    if (allocatedIndex < 0)
    {
        return -1;
    }

    Node freeNode{};
    if (!readNode(filename, allocatedIndex, freeNode) || freeNode.values[0] != -1)
    {
        return -1;
    }

    head.values[1] = freeNode.values[1];
    if (!writeNode(filename, 0, head))
    {
        return -1;
    }

    Node allocatedNode = emptyNode(-1);
    if (!writeNode(filename, allocatedIndex, allocatedNode))
    {
        return -1;
    }
    return allocatedIndex;
}


void CreateIndexFileFile(string filename, int numberOfRecords)
{
    if (numberOfRecords < 2)
    {
        throw invalid_argument("The index file needs at least a free-list head and a root node.");
    }

    ofstream file(filename, ios::binary | ios::trunc);
    if (!file)
    {
        throw runtime_error("Unable to create index file: " + filename);
    }

    for (int index = 0; index < numberOfRecords; ++index)
    {
        Node node = emptyNode(-1);
        node.values[1] = index + 1 < numberOfRecords ? index + 1 : -1;

        file.write(reinterpret_cast<const char*>(node.values), NODE_BYTES);
        if (!file)
        {
            throw runtime_error("Unable to initialize index file: " + filename);
        }
    }
}

void DisplayIndexFileContent(string filename)
{
    ifstream file(filename, ios::binary);
    if (!file)
    {
        throw runtime_error("Unable to open index file: " + filename);
    }

    Node node{};
    while (file.read(reinterpret_cast<char*>(node.values), NODE_BYTES))
    {
        for (int position = 0; position < NODE_INTS; ++position)
        {
            if (position != 0)
            {
                cout << " | ";
            }
            cout << node.values[position];
        }
        cout << '\n';
    }

    if (!file.eof())
    {
        throw runtime_error("Unable to read index file: " + filename);
    }
}
