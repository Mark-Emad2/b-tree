// File Management and Processing - Fall 2026 - Assignment 2
// Modified B-Tree index stored in a binary file  (implementation)
//
// Conventions:
//  * -1 = unused slot. Keys are >= 0 and sorted inside a node, unused slots at the end.
//  * Leaf node:      key[i] = record key,            ref[i] = byte offset in the data file.
//  * Non-leaf node:  key[i] = MAX key under child i, ref[i] = child node index.
//  * Node 0 is never used for data: its 2nd integer (key[0]) = first free node.
//    Every free node has flag -1 and its 2nd integer = next free node (last = -1).
//  * The root is always node 1.

#include "btree.h"
#include <fstream>
#include <iostream>
using namespace std;

// ======================================================================
// Low level helpers (read / write a node, free list)
// ======================================================================
static void clearNode(Node& n) {
    n.flag = -1;
    for (int i = 0; i < M; i++) { n.key[i] = -1; n.ref[i] = -1; }
}

static bool readNode(fstream& f, int idx, Node& n) {
    int buf[NODE_INTS];
    f.clear();
    f.seekg((long long)idx * NODE_BYTES, ios::beg);
    f.read((char*)buf, NODE_BYTES);
    if (!f) { f.clear(); return false; }
    n.flag = buf[0];
    for (int i = 0; i < M; i++) { n.key[i] = buf[1 + 2 * i]; n.ref[i] = buf[2 + 2 * i]; }
    return true;
}

static void writeNode(fstream& f, int idx, const Node& n) {
    int buf[NODE_INTS];
    buf[0] = n.flag;
    for (int i = 0; i < M; i++) { buf[1 + 2 * i] = n.key[i]; buf[2 + 2 * i] = n.ref[i]; }
    f.clear();
    f.seekp((long long)idx * NODE_BYTES, ios::beg);
    f.write((char*)buf, NODE_BYTES);
    f.flush();
}

static int countKeys(const Node& n) {            // number of used entries
    int c = 0;
    while (c < M && n.key[c] != -1) c++;
    return c;
}

static int maxKey(const Node& n) {               // largest key in the node (-1 if empty)
    int c = countKeys(n);
    return c ? n.key[c - 1] : -1;
}

static int findPos(const Node& n, int key) {     // position of key inside a leaf, or -1
    for (int i = 0; i < M && n.key[i] != -1; i++)
        if (n.key[i] == key) return i;
    return -1;
}

static int childPos(const Node& p, int child) {  // position of a child pointer inside a non-leaf, or -1
    for (int i = 0; i < M && p.key[i] != -1; i++)
        if (p.ref[i] == child) return i;
    return -1;
}

// Takes the first node of the free list (stored in node 0). Returns -1 if there is none.
static int allocateNode(fstream& f) {
    Node head, n;
    if (!readNode(f, 0, head)) return -1;
    int idx = head.key[0];
    if (idx == -1) return -1;
    if (!readNode(f, idx, n)) return -1;
    head.key[0] = n.key[0];                      // node 0 now points to the next free node
    writeNode(f, 0, head);
    clearNode(n);
    writeNode(f, idx, n);
    return idx;
}

// Puts a node back at the front of the free list.
static void freeNode(fstream& f, int idx) {
    Node head, n;
    readNode(f, 0, head);
    clearNode(n);
    n.key[0] = head.key[0];
    writeNode(f, idx, n);
    head.key[0] = idx;
    writeNode(f, 0, head);
}

static int freeNodeCount(fstream& f) {           // length of the free list
    Node head, n;
    if (!readNode(f, 0, head)) return 0;
    int c = 0, idx = head.key[0];
    while (idx != -1 && c < 1000000) {
        if (!readNode(f, idx, n)) break;
        c++;
        idx = n.key[0];
    }
    return c;
}

// ======================================================================
// Create / Display
// ======================================================================
void CreateIndexFileFile(string filename, int numberOfRecords) {
    ofstream out(filename.c_str(), ios::binary | ios::trunc);
    for (int i = 0; i < numberOfRecords; i++) {
        int buf[NODE_INTS];
        for (int j = 0; j < NODE_INTS; j++) buf[j] = -1;
        buf[1] = (i + 1 < numberOfRecords) ? i + 1 : -1;   // next free node
        out.write((char*)buf, NODE_BYTES);
    }
}

void DisplayIndexFileContent(string filename) {
    ifstream in(filename.c_str(), ios::binary);
    if (!in) { cout << "File not found: " << filename << "\n"; return; }
    int buf[NODE_INTS];
    while (in.read((char*)buf, NODE_BYTES)) {
        for (int j = 0; j < NODE_INTS; j++) cout << buf[j] << (j + 1 < NODE_INTS ? " " : "");
        cout << "\n";
    }
}

// ======================================================================
// Search
// ======================================================================
// Walks from the root (node 1) down to the leaf that should contain 'key'.
// path[] receives the visited node indices (root first, leaf last) - this is the
// array the assignment hint asks for. Returns the leaf index, or -1 if the tree is empty.
static int findLeaf(fstream& f, int key, int path[], int& pathLen) {
    pathLen = 0;
    Node n;
    if (!readNode(f, 1, n) || n.flag == -1) return -1;
    int idx = 1;
    while (true) {
        if (pathLen >= MAX_DEPTH) return -1;
        path[pathLen++] = idx;
        if (n.flag == 0) return idx;
        if (n.flag != 1) return -1;
        int c = countKeys(n);
        int i = 0;
        while (i < c - 1 && n.key[i] < key) i++;   // first child whose max >= key, else the last child
        idx = n.ref[i];
        if (!readNode(f, idx, n)) return -1;
    }
}

int SearchARecord(string filename, int RecordID) {
    fstream f(filename.c_str(), ios::in | ios::binary);
    if (!f) return -1;
    int path[MAX_DEPTH], len;
    int leafIdx = findLeaf(f, RecordID, path, len);
    if (leafIdx == -1) return -1;
    Node leaf;
    readNode(f, leafIdx, leaf);
    int pos = findPos(leaf, RecordID);
    return pos < 0 ? -1 : leaf.ref[pos];
}

// ======================================================================
// Insert
// ======================================================================
// After a node changed, make every ancestor's key equal to the max key of its child.
// 'level' is the index inside path[] of the node that changed.
static void fixUp(fstream& f, int path[], int level) {
    for (int lv = level; lv >= 1; lv--) {
        Node child, par;
        readNode(f, path[lv], child);
        readNode(f, path[lv - 1], par);
        int pos = childPos(par, path[lv]);
        if (pos < 0) return;
        int m = maxKey(child);
        if (par.key[pos] == m) return;            // already correct -> ancestors are correct too
        par.key[pos] = m;
        writeNode(f, path[lv - 1], par);
    }
}

// The node path[level] is full and has to absorb one more entry: k[]/r[] hold the 6 sorted
// entries (5 old + 1 new). Split them 3/3. Left half stays in the old node, right half goes
// to a new node and is inserted into the parent (which may split too -> recursion).
// If the node is the root, both halves go to NEW nodes and the root (node 1) becomes
// a non-leaf with two children, so the root index never changes.
static void splitUp(fstream& f, int path[], int level, int flag, int k[], int r[]) {
    int X = path[level];
    Node a, b;
    clearNode(a); clearNode(b);
    a.flag = b.flag = flag;
    for (int i = 0; i < 3; i++) {
        a.key[i] = k[i];     a.ref[i] = r[i];
        b.key[i] = k[3 + i]; b.ref[i] = r[3 + i];
    }

    if (level == 0) {                              // ---- root split ----
        int L = allocateNode(f);
        int R = allocateNode(f);
        writeNode(f, L, a);
        writeNode(f, R, b);
        Node root;
        clearNode(root);
        root.flag = 1;
        root.key[0] = k[2]; root.ref[0] = L;
        root.key[1] = k[5]; root.ref[1] = R;
        writeNode(f, X, root);
        return;
    }

    int N = allocateNode(f);                       // ---- normal split ----
    writeNode(f, X, a);
    writeNode(f, N, b);

    Node P;
    readNode(f, path[level - 1], P);
    int pos = childPos(P, X);
    int c = countKeys(P);
    if (c < M) {                                   // parent has room: put (k[5], N) after X
        for (int i = c; i > pos + 1; i--) { P.key[i] = P.key[i - 1]; P.ref[i] = P.ref[i - 1]; }
        P.key[pos] = k[2];                         // X now ends at k[2]
        P.key[pos + 1] = k[5]; P.ref[pos + 1] = N;
        writeNode(f, path[level - 1], P);
        fixUp(f, path, level - 1);                 // the parent's max may have changed
    } else {                                       // parent is full as well: split it too
        int k2[M + 1], r2[M + 1], j = 0;
        for (int i = 0; i < M; i++) {
            if (i == pos) {
                k2[j] = k[2]; r2[j] = X; j++;
                k2[j] = k[5]; r2[j] = N; j++;
            } else {
                k2[j] = P.key[i]; r2[j] = P.ref[i]; j++;
            }
        }
        splitUp(f, path, level - 1, 1, k2, r2);
    }
}

// Returns -1 if there is no place (no free node / duplicate key / bad key),
// otherwise the index of the node where the new record was inserted.
int InsertNewRecordAtIndex(string filename, int Key, int ByteOffset) {
    if (Key < 0) return -1;
    fstream f(filename.c_str(), ios::in | ios::out | ios::binary);
    if (!f) return -1;

    Node root;
    if (!readNode(f, 1, root)) return -1;

    // ---- case 1: empty tree -> node 1 becomes the root leaf ----
    if (root.flag == -1) {
        int idx = allocateNode(f);
        if (idx == -1) return -1;
        if (idx != 1) { freeNode(f, idx); return -1; }
        Node leaf;
        clearNode(leaf);
        leaf.flag = 0;
        leaf.key[0] = Key;
        leaf.ref[0] = ByteOffset;
        writeNode(f, 1, leaf);
        return 1;
    }

    int path[MAX_DEPTH], pathLen;
    int leafIdx = findLeaf(f, Key, path, pathLen);
    if (leafIdx == -1) return -1;
    Node leaf;
    readNode(f, leafIdx, leaf);
    if (findPos(leaf, Key) >= 0) return -1;        // duplicate key

    int c = countKeys(leaf);

    // ---- case 2: leaf has room -> sorted insert ----
    if (c < M) {
        int i = c;
        while (i > 0 && leaf.key[i - 1] > Key) {
            leaf.key[i] = leaf.key[i - 1];
            leaf.ref[i] = leaf.ref[i - 1];
            i--;
        }
        leaf.key[i] = Key;
        leaf.ref[i] = ByteOffset;
        writeNode(f, leafIdx, leaf);
        fixUp(f, path, pathLen - 1);               // needed when Key is the new max of the leaf
        return leafIdx;
    }

    // ---- leaf is full: build the 6 sorted entries ----
    int k[M + 1], r[M + 1];
    int j = 0;
    bool placed = false;
    for (int i = 0; i < M; i++) {
        if (!placed && Key < leaf.key[i]) { k[j] = Key; r[j] = ByteOffset; j++; placed = true; }
        k[j] = leaf.key[i]; r[j] = leaf.ref[i]; j++;
    }
    if (!placed) { k[j] = Key; r[j] = ByteOffset; j++; }

    // ---- case 3: redistribution with the LEFT sibling (same parent) ----
    if (pathLen >= 2) {
        Node P;
        readNode(f, path[pathLen - 2], P);
        int pos = childPos(P, leafIdx);
        if (pos > 0) {
            int leftIdx = P.ref[pos - 1];
            Node left;
            readNode(f, leftIdx, left);
            int lc = countKeys(left);
            if (lc < M) {
                left.key[lc] = k[0];               // smallest of the 6 entries moves to the left sibling
                left.ref[lc] = r[0];
                for (int i = 0; i < M; i++) { leaf.key[i] = k[i + 1]; leaf.ref[i] = r[i + 1]; }
                P.key[pos - 1] = k[0];             // new max of the left sibling
                writeNode(f, leftIdx, left);
                writeNode(f, leafIdx, leaf);
                writeNode(f, path[pathLen - 2], P);
                fixUp(f, path, pathLen - 1);       // the leaf's max may have changed too
                return (Key == k[0]) ? leftIdx : leafIdx;
            }
        }
    }

    // ---- case 4: split. First make sure there are enough free nodes (nothing is written
    //      if there are not, so a failed insert leaves the file untouched) ----
    int need = 0;
    bool allFull = true;
    for (int lv = pathLen - 1; lv >= 0; lv--) {
        Node t;
        readNode(f, path[lv], t);
        if (countKeys(t) == M) need++;
        else { allFull = false; break; }
    }
    if (allFull) need++;                           // a root split needs two new nodes
    if (freeNodeCount(f) < need) return -1;

    splitUp(f, path, pathLen - 1, 0, k, r);

    int p2[MAX_DEPTH], l2;
    return findLeaf(f, Key, p2, l2);               // the leaf that now holds the new key
}

// ======================================================================
// Delete (extra)  -  borrow from a sibling or merge when a node gets under MIN_KEYS entries
// ======================================================================
static void removeEntry(Node& n, int pos) {        // shift left over position pos
    int c = countKeys(n);
    for (int i = pos; i < c - 1; i++) { n.key[i] = n.key[i + 1]; n.ref[i] = n.ref[i + 1]; }
    n.key[c - 1] = -1;
    n.ref[c - 1] = -1;
}

static void rebalance(fstream& f, int path[], int level) {
    Node X;
    readNode(f, path[level], X);
    int c = countKeys(X);

    if (level == 0) {                              // root
        if (X.flag == 0) {
            if (c == 0) freeNode(f, path[0]);      // tree became empty
        } else if (c == 1) {                       // root with one child: the child becomes the root
            int cidx = X.ref[0];
            Node C;
            readNode(f, cidx, C);
            writeNode(f, path[0], C);
            freeNode(f, cidx);
        }
        return;
    }

    if (c >= MIN_KEYS) { fixUp(f, path, level); return; }

    Node P;
    readNode(f, path[level - 1], P);
    int pc = countKeys(P);
    int pos = childPos(P, path[level]);
    if (pos < 0 || pc < 2) { fixUp(f, path, level); return; }

    // 1) borrow the last entry of the left sibling
    if (pos > 0) {
        int li = P.ref[pos - 1];
        Node L;
        readNode(f, li, L);
        int lc = countKeys(L);
        if (lc > MIN_KEYS) {
            for (int i = c; i > 0; i--) { X.key[i] = X.key[i - 1]; X.ref[i] = X.ref[i - 1]; }
            X.key[0] = L.key[lc - 1];
            X.ref[0] = L.ref[lc - 1];
            L.key[lc - 1] = -1;
            L.ref[lc - 1] = -1;
            P.key[pos - 1] = L.key[lc - 2];
            writeNode(f, li, L);
            writeNode(f, path[level], X);
            writeNode(f, path[level - 1], P);
            fixUp(f, path, level);
            return;
        }
    }
    // 2) borrow the first entry of the right sibling
    if (pos < pc - 1) {
        int ri = P.ref[pos + 1];
        Node R;
        readNode(f, ri, R);
        int rc = countKeys(R);
        if (rc > MIN_KEYS) {
            X.key[c] = R.key[0];
            X.ref[c] = R.ref[0];
            removeEntry(R, 0);
            writeNode(f, ri, R);
            writeNode(f, path[level], X);
            fixUp(f, path, level);
            return;
        }
    }
    // 3) merge with a sibling (both have few entries, so everything fits in one node)
    if (pos > 0) {                                 // merge X into the left sibling
        int li = P.ref[pos - 1];
        Node L;
        readNode(f, li, L);
        int lc = countKeys(L);
        for (int i = 0; i < c; i++) { L.key[lc + i] = X.key[i]; L.ref[lc + i] = X.ref[i]; }
        writeNode(f, li, L);
        freeNode(f, path[level]);
        P.key[pos - 1] = maxKey(L);
        removeEntry(P, pos);
    } else {                                       // merge the right sibling into X
        int ri = P.ref[1];
        Node R;
        readNode(f, ri, R);
        int rc = countKeys(R);
        for (int i = 0; i < rc; i++) { X.key[c + i] = R.key[i]; X.ref[c + i] = R.ref[i]; }
        writeNode(f, path[level], X);
        freeNode(f, ri);
        P.key[0] = maxKey(X);
        removeEntry(P, 1);
    }
    writeNode(f, path[level - 1], P);
    rebalance(f, path, level - 1);                 // the parent lost an entry -> it may underflow
}

bool DeleteRecordFromIndex(string filename, int Key) {
    fstream f(filename.c_str(), ios::in | ios::out | ios::binary);
    if (!f) return false;
    int path[MAX_DEPTH], pathLen;
    int leafIdx = findLeaf(f, Key, path, pathLen);
    if (leafIdx == -1) return false;
    Node leaf;
    readNode(f, leafIdx, leaf);
    int pos = findPos(leaf, Key);
    if (pos < 0) return false;
    removeEntry(leaf, pos);
    writeNode(f, leafIdx, leaf);
    rebalance(f, path, pathLen - 1);
    return true;
}
