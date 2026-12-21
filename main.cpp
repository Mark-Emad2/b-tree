#include "FileManager.h"
#include "Insert.h"
#include "Search.h"
#include <exception>
#include <iostream>
#include <limits>
#include <utility>
#include <vector>
using namespace std;

namespace
{
    // Reads one integer; asks again if the user types something that is not a number.
    bool readInt(const string& label, int& value)
    {
        cout << label;
        while (!(cin >> value))
        {
            if (cin.eof())
            {
                return false;
            }
            cin.clear();
            cin.ignore(numeric_limits<streamsize>::max(), '\n');
            cout << "Please enter a number: ";
        }
        return true;
    }

    void printMenu(const string& filename)
    {
        cout << "\n========== B-Tree Index (file: " << filename << ") ==========\n"
             << "1) Create index file\n"
             << "2) Insert a record (key, byte offset)\n"
             << "3) Search for a record\n"
             << "4) Display index file\n"
             << "5) Run the PDF example (creates a fresh file with 10 nodes)\n"
             << "6) Change file name\n"
             << "0) Exit\n";
    }

    void runPdfExample(const string& filename)
    {
        CreateIndexFileFile(filename, 10);
        const vector<pair<int, int>> records{
            {3, 12}, {7, 24}, {10, 48}, {24, 60}, {14, 72}, {19, 84}, {30, 96}, {15, 108},
            {1, 120}, {5, 132}, {2, 144}, {8, 156}, {9, 168}, {6, 180}, {4, 192},
            {11, 204}, {12, 216}, {13, 228}, {17, 240}, {18, 252}, {16, 264}, {0, 276}};
        for (const auto& record : records)
        {
            const int node = InsertNewRecordAtIndex(filename, record.first, record.second);
            cout << "Insert (" << record.first << ", " << record.second << ") -> "
                 << (node < 0 ? string("FAILED") : "node " + to_string(node)) << '\n';
        }
        cout << "\nFinal index file:\n";
        DisplayIndexFileContent(filename);
    }
}

int main()
{
    string filename = "index.bin";
    int choice = -1;

    while (choice != 0)
    {
        printMenu(filename);
        if (!readInt("Choice: ", choice))
        {
            break;
        }

        try
        {
            if (choice == 1)
            {
                int nodes;
                if (!readInt("Number of nodes (at least 2): ", nodes)) break;
                CreateIndexFileFile(filename, nodes);
                cout << "Index file created.\n";
            }
            else if (choice == 2)
            {
                int key, offset;
                if (!readInt("Key: ", key) || !readInt("Byte offset: ", offset)) break;
                const int node = InsertNewRecordAtIndex(filename, key, offset);
                if (node < 0)
                {
                    cout << "Insert failed (no free node, duplicate key, or invalid key).\n";
                }
                else
                {
                    cout << "Inserted in node " << node << ".\n";
                }
            }
            else if (choice == 3)
            {
                int key;
                if (!readInt("Key to search for: ", key)) break;
                const int offset = SearchARecord(filename, key);
                if (offset < 0)
                {
                    cout << "Key " << key << " not found.\n";
                }
                else
                {
                    cout << "Key " << key << " found, byte offset = " << offset << ".\n";
                }
            }
            else if (choice == 4)
            {
                DisplayIndexFileContent(filename);
            }
            else if (choice == 5)
            {
                runPdfExample(filename);
            }
            else if (choice == 6)
            {
                cout << "New file name: ";
                cin >> filename;
            }
            else if (choice != 0)
            {
                cout << "Invalid choice.\n";
            }
        }
        catch (const exception& e)
        {
            cout << "Error: " << e.what() << '\n';
        }
    }
    return 0;
}