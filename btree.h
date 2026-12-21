// File Management and Processing - Fall 2026 - Assignment 2
// Modified B-Tree index stored in a binary file.
#ifndef BTREE_H
#define BTREE_H

#include <string>
using std::string;

const int M = 5;                                  // keys (descendants) per node
const int NODE_INTS = 2 * M + 1;                  // 11 integers per node
const int NODE_BYTES = NODE_INTS * (int)sizeof(int);
const int MAX_DEPTH = 32;                         // max height we can handle
const int MIN_KEYS = 2;                           // minimum entries of a non-root node (used by deletion)

// One node = 11 ints in the file: flag, key0, ref0, key1, ref1, ... key4, ref4
struct Node {
    int flag;     //  0 = leaf, 1 = non-leaf, -1 = empty (free) node
    int key[M];   //  empty node: key[0] = index of the NEXT free node
    int ref[M];   //  leaf: byte offset in the data file | non-leaf: child node index
};

// ---- Required functions (names/signatures from the assignment) ----
void CreateIndexFileFile(string filename, int numberOfRecords);
int  InsertNewRecordAtIndex(string filename, int Key, int ByteOffset); // -1 = no place / duplicate, else node index
void DisplayIndexFileContent(string filename);
int  SearchARecord(string filename, int RecordID);                     // -1 = not found, else byte offset

// ---- Extra: the assignment also says the program must handle deletion ----
bool DeleteRecordFromIndex(string filename, int Key);

#endif
