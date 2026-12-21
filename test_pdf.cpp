// Automatic tests:
//  1) replays every insertion of the assignment PDF and compares the file with the PDF tables
//  2) failure cases (no free node, duplicate)
//  3) random stress test (insert / delete / search) checked against std::map + structure validation
#include "btree.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <map>
#include <set>
#include <cstdlib>
using namespace std;

static int failures = 0;
static void check(bool ok, const string& what) {
    if (!ok) { failures++; cout << "  FAIL: " << what << "\n"; }
}

// ---- read the whole file as nodes of 11 ints ----
static vector<vector<int> > readAll(const string& fn) {
    ifstream in(fn.c_str(), ios::binary);
    vector<vector<int> > v;
    vector<int> buf(NODE_INTS);
    while (in.read((char*)&buf[0], NODE_BYTES)) v.push_back(buf);
    return v;
}

// expected rows are written compactly; missing trailing values are -1
static vector<int> parseRow(const string& s) {
    vector<int> r;
    istringstream is(s);
    int x;
    while (is >> x) r.push_back(x);
    while ((int)r.size() < NODE_INTS) r.push_back(-1);
    return r;
}

static void expectFile(const string& fn, const vector<string>& rows, const string& label) {
    vector<vector<int> > got = readAll(fn);
    bool ok = got.size() == rows.size();
    for (size_t i = 0; ok && i < rows.size(); i++) ok = (got[i] == parseRow(rows[i]));
    cout << (ok ? "  PASS: " : "  FAIL: ") << label << "\n";
    if (!ok) {
        failures++;
        cout << "  expected:\n";
        for (size_t i = 0; i < rows.size(); i++) { vector<int> r = parseRow(rows[i]); cout << "   "; for (size_t j = 0; j < r.size(); j++) cout << r[j] << " "; cout << "\n"; }
        cout << "  got:\n";
        for (size_t i = 0; i < got.size(); i++) { cout << "   "; for (size_t j = 0; j < got[i].size(); j++) cout << got[i][j] << " "; cout << "\n"; }
    }
}

// ---- structure validation (used by the stress test) ----
static void collect(const vector<vector<int> >& nd, int idx, int depth, int& leafDepth, set<int>& seen,
                    vector<pair<int,int> >& entries, int& maxOut, bool& ok, bool isRoot) {
    if (idx < 1 || idx >= (int)nd.size() || seen.count(idx)) { ok = false; return; }
    seen.insert(idx);
    const vector<int>& n = nd[idx];
    int c = 0;
    while (c < M && n[1 + 2 * c] != -1) c++;
    if (c == 0) { ok = false; return; }
    if (!isRoot && c < MIN_KEYS) ok = false;
    for (int i = 1; i < c; i++) if (n[1 + 2 * i] <= n[1 + 2 * (i - 1)]) ok = false;
    for (int i = c; i < M; i++) if (n[1 + 2 * i] != -1 || n[2 + 2 * i] != -1) ok = false;
    if (n[0] == 0) {
        if (leafDepth == -1) leafDepth = depth; else if (leafDepth != depth) ok = false;
        for (int i = 0; i < c; i++) entries.push_back(make_pair(n[1 + 2 * i], n[2 + 2 * i]));
        maxOut = n[1 + 2 * (c - 1)];
    } else if (n[0] == 1) {
        if (isRoot && c < 2) ok = false;
        for (int i = 0; i < c; i++) {
            int m = -1;
            collect(nd, n[2 + 2 * i], depth + 1, leafDepth, seen, entries, m, ok, false);
            if (m != n[1 + 2 * i]) ok = false;           // key must equal the max of the child
            if (i == c - 1) maxOut = m;
        }
    } else ok = false;
}

static bool validate(const string& fn, const map<int,int>& model) {
    vector<vector<int> > nd = readAll(fn);
    bool ok = true;
    set<int> used;
    vector<pair<int,int> > entries;
    if (nd[1][0] != -1) {
        int leafDepth = -1, m = -1;
        collect(nd, 1, 0, leafDepth, used, entries, m, ok, true);
    }
    // free list + used nodes must cover every node 1..n-1 exactly once
    set<int> freeSet;
    int idx = nd[0][1];
    while (idx != -1) {
        if (idx < 1 || idx >= (int)nd.size() || freeSet.count(idx) || nd[idx][0] != -1 || used.count(idx)) { ok = false; break; }
        freeSet.insert(idx);
        idx = nd[idx][1];
    }
    if (ok && (int)(used.size() + freeSet.size()) != (int)nd.size() - 1) ok = false;
    // leaf contents must equal the model (sorted order)
    if (entries.size() != model.size()) ok = false;
    else {
        size_t i = 0;
        for (map<int,int>::const_iterator it = model.begin(); it != model.end(); ++it, ++i)
            if (entries[i].first != it->first || entries[i].second != it->second) { ok = false; break; }
    }
    return ok;
}

int main() {
    const string fn = "test_index.bin";

    cout << "== Test 1: assignment PDF example ==\n";
    CreateIndexFileFile(fn, 10);
    expectFile(fn, {"-1 1","-1 2","-1 3","-1 4","-1 5","-1 6","-1 7","-1 8","-1 9","-1 -1"}, "initial file (10 records)");

    int ins[][2] = {{3,12},{7,24},{10,48},{24,60},{14,72}};
    for (int i = 0; i < 5; i++) InsertNewRecordAtIndex(fn, ins[i][0], ins[i][1]);
    expectFile(fn, {"-1 2","0 3 12 7 24 10 48 14 72 24 60","-1 3","-1 4","-1 5","-1 6","-1 7","-1 8","-1 9","-1 -1"}, "after 3,7,10,24,14");

    int r = InsertNewRecordAtIndex(fn, 19, 84);
    check(r == 3, "insert 19 returns node 3");
    expectFile(fn, {"-1 4","1 10 2 24 3","0 3 12 7 24 10 48","0 14 72 19 84 24 60","-1 5","-1 6","-1 7","-1 8","-1 9","-1 -1"}, "after 19 (first split, root becomes non-leaf)");

    InsertNewRecordAtIndex(fn, 30, 196); /* PDF text says 96 but every PDF table shows 196 */ InsertNewRecordAtIndex(fn, 15, 108);
    InsertNewRecordAtIndex(fn, 1, 120);  InsertNewRecordAtIndex(fn, 5, 132);
    expectFile(fn, {"-1 4","1 10 2 30 3","0 1 120 3 12 5 132 7 24 10 48","0 14 72 15 108 19 84 24 60 30 196","-1 5","-1 6","-1 7","-1 8","-1 9","-1 -1"}, "after 30,15,1,5");

    InsertNewRecordAtIndex(fn, 2, 144);
    expectFile(fn, {"-1 5","1 3 2 10 4 30 3","0 1 120 2 144 3 12","0 14 72 15 108 19 84 24 60 30 196","0 5 132 7 24 10 48","-1 6","-1 7","-1 8","-1 9","-1 -1"}, "after 2");

    InsertNewRecordAtIndex(fn, 8, 156); InsertNewRecordAtIndex(fn, 9, 168);
    expectFile(fn, {"-1 5","1 3 2 10 4 30 3","0 1 120 2 144 3 12","0 14 72 15 108 19 84 24 60 30 196","0 5 132 7 24 8 156 9 168 10 48","-1 6","-1 7","-1 8","-1 9","-1 -1"}, "after 8,9");

    r = InsertNewRecordAtIndex(fn, 6, 180);
    check(r == 4, "insert 6 returns node 4");
    expectFile(fn, {"-1 5","1 5 2 10 4 30 3","0 1 120 2 144 3 12 5 132","0 14 72 15 108 19 84 24 60 30 196","0 6 180 7 24 8 156 9 168 10 48","-1 6","-1 7","-1 8","-1 9","-1 -1"}, "after 6 (redistribution)");

    InsertNewRecordAtIndex(fn, 4, 192);
    expectFile(fn, {"-1 5","1 5 2 10 4 30 3","0 1 120 2 144 3 12 4 192 5 132","0 14 72 15 108 19 84 24 60 30 196","0 6 180 7 24 8 156 9 168 10 48","-1 6","-1 7","-1 8","-1 9","-1 -1"}, "after 4");

    InsertNewRecordAtIndex(fn, 11, 204);
    expectFile(fn, {"-1 6","1 5 2 10 4 15 3 30 5","0 1 120 2 144 3 12 4 192 5 132","0 11 204 14 72 15 108","0 6 180 7 24 8 156 9 168 10 48","0 19 84 24 60 30 196","-1 7","-1 8","-1 9","-1 -1"}, "after 11");

    InsertNewRecordAtIndex(fn, 12, 216); InsertNewRecordAtIndex(fn, 13, 228);
    InsertNewRecordAtIndex(fn, 17, 240); InsertNewRecordAtIndex(fn, 18, 252);
    expectFile(fn, {"-1 6","1 5 2 10 4 15 3 30 5","0 1 120 2 144 3 12 4 192 5 132","0 11 204 12 216 13 228 14 72 15 108","0 6 180 7 24 8 156 9 168 10 48","0 17 240 18 252 19 84 24 60 30 196","-1 7","-1 8","-1 9","-1 -1"}, "after 12,13,17,18");

    InsertNewRecordAtIndex(fn, 16, 264);
    expectFile(fn, {"-1 7","1 5 2 10 4 15 3 18 5 30 6","0 1 120 2 144 3 12 4 192 5 132","0 11 204 12 216 13 228 14 72 15 108","0 6 180 7 24 8 156 9 168 10 48","0 16 264 17 240 18 252","0 19 84 24 60 30 196","-1 8","-1 9","-1 -1"}, "after 16");

    r = InsertNewRecordAtIndex(fn, 0, 276);
    check(r == 2, "insert 0 returns node 2");
    expectFile(fn, {"-1 -1","1 10 8 30 9","0 0 276 1 120 2 144","0 11 204 12 216 13 228 14 72 15 108","0 6 180 7 24 8 156 9 168 10 48","0 16 264 17 240 18 252","0 19 84 24 60 30 196","0 3 12 4 192 5 132","1 2 2 5 7 10 4","1 15 3 18 5 30 6"}, "after 0 (internal split + root split)");

    cout << "\n== Test 2: search / failures ==\n";
    check(SearchARecord(fn, 17) == 240, "search 17 -> 240");
    check(SearchARecord(fn, 0) == 276, "search 0 -> 276");
    check(SearchARecord(fn, 30) == 196, "search 30 -> 196");
    check(SearchARecord(fn, 99) == -1, "search 99 -> -1");
    check(SearchARecord(fn, 20) == -1, "search 20 -> -1");
    check(InsertNewRecordAtIndex(fn, 17, 1) == -1, "duplicate insert -> -1");
    // no free node left and a leaf needs a split: key 20 goes to leaf [19,24,30] (has room) so use a full leaf
    check(InsertNewRecordAtIndex(fn, 20, 5) >= 0, "insert 20 (room in leaf)");
    vector<vector<int> > before = readAll(fn);
    check(InsertNewRecordAtIndex(fn, 100, 1) >= 0, "insert 100 (room in leaf)");
    CreateIndexFileFile(fn, 2);                       // only node 1 can be used
    for (int k = 1; k <= 5; k++) InsertNewRecordAtIndex(fn, k, k * 10);
    vector<vector<int> > full = readAll(fn);
    check(InsertNewRecordAtIndex(fn, 6, 60) == -1, "no free node -> -1");
    check(readAll(fn) == full, "failed insert leaves the file unchanged");
    CreateIndexFileFile(fn, 1);
    check(InsertNewRecordAtIndex(fn, 1, 1) == -1, "file with only node 0 -> -1");

    cout << "\n== Test 3: random stress test (insert / delete / search vs std::map) ==\n";
    srand(12345);
    for (int round = 0; round < 6; round++) {
        int nodes = (round % 2) ? 40 : 400;               // small files hit the 'no free node' case
        int range = (round % 3 == 0) ? 60 : 3000;
        CreateIndexFileFile(fn, nodes);
        map<int,int> model;
        bool ok = validate(fn, model);
        for (int step = 0; step < 4000 && ok; step++) {
            int op = rand() % 10;
            int key = rand() % range;
            if (op < 5) {                                    // insert
                int off = rand() % 100000;
                int res = InsertNewRecordAtIndex(fn, key, off);
                if (res >= 0) {
                    if (model.count(key)) ok = false;
                    model[key] = off;
                }   // res == -1: duplicate, or a split needed more free nodes than exist (file must stay valid)
            } else if (op < 8) {                             // delete
                bool d = DeleteRecordFromIndex(fn, key);
                if (d != (model.count(key) > 0)) ok = false;
                model.erase(key);
            } else {                                         // search
                int s = SearchARecord(fn, key);
                map<int,int>::iterator it = model.find(key);
                if ((it == model.end() && s != -1) || (it != model.end() && s != it->second)) ok = false;
            }
            if (ok) ok = validate(fn, model);
            if (!ok) cout << "  round " << round << " broke at step " << step << " (key " << key << ", op " << op << ")\n";
        }
        // delete everything: the tree must end empty and all nodes must be free again
        for (map<int,int>::iterator it = model.begin(); ok && it != model.end(); ) {
            int k = it->first; ++it;
            ok = DeleteRecordFromIndex(fn, k);
        }
        model.clear();
        if (ok) ok = validate(fn, model);
        vector<vector<int> > nd = readAll(fn);
        if (ok && nd[1][0] != -1) ok = false;
        cout << (ok ? "  PASS" : "  FAIL") << ": round " << round << " (" << nodes << " nodes, keys 0.." << range - 1 << ")\n";
        if (!ok) failures++;
    }

    remove(fn.c_str());
    cout << "\n" << (failures == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED") << "\n";
    return failures == 0 ? 0 : 1;
}
