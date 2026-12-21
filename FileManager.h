#ifndef FILE_MANAGER_H
#define FILE_MANAGER_H
#include <string>
#include "Node.h"
using namespace std;

bool readNode(string filename, int nodeIndex, Node& node);
bool writeNode(string filename, int nodeIndex, const Node& node);
int allocateFreeNode(string filename);
void CreateIndexFileFile(string filename, int numberOfRecords);
void DisplayIndexFileContent(string filename);

#endif