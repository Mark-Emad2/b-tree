// Simple menu to try the Modified B-Tree index by hand.
#include "btree.h"
#include <iostream>
using namespace std;

int main() {
    string file = "index.bin";
    int choice;
    do {
        cout << "\n===== Modified B-Tree (file: " << file << ") =====\n"
             << "1) Create index file\n2) Insert (key, byte offset)\n3) Search\n"
             << "4) Display file\n5) Delete\n6) Change file name\n0) Exit\nChoice: ";
        if (!(cin >> choice)) break;
        if (choice == 1) {
            int n;
            cout << "Number of nodes: ";
            cin >> n;
            CreateIndexFileFile(file, n);
        } else if (choice == 2) {
            int k, off;
            cout << "Key and byte offset: ";
            cin >> k >> off;
            int r = InsertNewRecordAtIndex(file, k, off);
            if (r == -1) cout << "Insert failed (no place, duplicate key or invalid key).\n";
            else cout << "Inserted in node " << r << "\n";
        } else if (choice == 3) {
            int k;
            cout << "Key: ";
            cin >> k;
            int r = SearchARecord(file, k);
            if (r == -1) cout << "Not found.\n";
            else cout << "Found, byte offset = " << r << "\n";
        } else if (choice == 4) {
            DisplayIndexFileContent(file);
        } else if (choice == 5) {
            int k;
            cout << "Key: ";
            cin >> k;
            cout << (DeleteRecordFromIndex(file, k) ? "Deleted.\n" : "Key not found.\n");
        } else if (choice == 6) {
            cout << "New file name: ";
            cin >> file;
        }
    } while (choice != 0);
    return 0;
}
