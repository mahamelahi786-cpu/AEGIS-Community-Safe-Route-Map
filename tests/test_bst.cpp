#include <iostream>
#include <cassert>
#include <vector>
#include <string>
#include <type_traits>

#include "../server/ds/bst.h"

using namespace std;

int main(){

    BST tree;

    assert(tree.empty());
    assert(tree.inOrder().empty());
    cout << "Test 1 passed: Empty BST\n";

    assert(tree.insert("Mall Road", 1));
    assert(tree.insert("Canal Road", 2));
    assert(tree.insert("University", 3));
    assert(tree.insert("Cafe", 4));
    assert(tree.insert("Hospital", 5));
    assert(tree.insert("Garden Road", 6));

    assert(!tree.empty());
    cout << "Test 2 passed: Place insertion\n";

    assert(tree.search("Canal Road") == 2);
    assert(tree.search("University") == 3);
    cout << "Test 3 passed: Existing place search\n";
 
    assert(tree.search("Unknown Road") == -1);
    cout << "Test 4 passed: Missing place search\n";

    assert(tree.search("CANAL ROAD") == 2);
    assert(tree.search("canal road") == 2);
    assert(tree.search("CaNaL RoAd") == 2);
    cout << "Test 5 passed: Case-insensitive search\n";

    assert(tree.contains("Hospital"));
    assert(!tree.contains("Unknown"));
    cout << "Test 6 passed: Contains\n";

    assert(!tree.insert("Canal Road", 20));
    assert(!tree.insert("CANAL ROAD", 21));
    assert(tree.search("Canal Road") == 2);
    cout << "Test 7 passed: Duplicate names rejected\n";

    assert(!tree.insert("", 10));
    assert(!tree.insert("Invalid Place", -1));
    cout << "Test 8 passed: Invalid insertion rejected\n";

    vector<string> expected = {
        "Cafe",
        "Canal Road",
        "Garden Road",
        "Hospital",
        "Mall Road",
        "University"
    };

    assert(tree.inOrder() == expected);
    cout << "Test 9 passed: Alphabetical traversal\n";

    vector<string> expectedPrefix = {
        "Cafe",
        "Canal Road"
    };

    assert(tree.prefixSearch("ca") == expectedPrefix);
    cout << "Test 10 passed: Prefix search\n";

    assert(tree.prefixSearch("CA") == expectedPrefix);
    cout << "Test 11 passed: Case-insensitive prefix\n";

    assert(tree.prefixSearch("xyz").empty());
    cout << "Test 12 passed: Missing prefix\n";

    assert(tree.prefixSearch("") == expected);
    cout << "Test 13 passed: Empty prefix\n";

    assert(tree.prefixSearch("ca", 1) == vector<string>({"Cafe"}));
    assert(tree.prefixSearch("ca", 0).empty());
    assert(tree.prefixSearch("ca", -1).empty());
    cout << "Test 14 passed: Result limit\n";

    {
        BST largeTree;

        for(int i = 0; i < 20; i++){
            assert(largeTree.insert("Street " + to_string(i), i));
        }

        assert(largeTree.prefixSearch("street").size() == 10);
        assert(largeTree.prefixSearch("street", 50).size() == 10);
    }

    cout << "Test 15 passed: Maximum 10 suggestions\n";
    assert(tree.remove("Cafe"));
    assert(!tree.contains("Cafe"));
    cout << "Test 16 passed: Leaf deletion\n";

    assert(tree.remove("Hospital"));
    assert(!tree.contains("Hospital"));
    assert(tree.contains("Garden Road"));
    cout << "Test 17 passed: One-child deletion\n";

    assert(tree.remove("Mall Road"));
    assert(!tree.contains("Mall Road"));

    vector<string> afterDeletion = {
        "Canal Road",
        "Garden Road",
        "University"
    };

    assert(tree.inOrder() == afterDeletion);
    assert(tree.search("University") == 3);
    cout << "Test 18 passed: Two-child deletion\n";

    assert(!tree.remove("Unknown"));
    cout << "Test 19 passed: Missing deletion\n";

    {
        BST smallTree;
        smallTree.insert("B", 1);
        smallTree.insert("A", 2);
        smallTree.insert("C", 3);

        assert(smallTree.remove("B"));
        assert(smallTree.remove("A"));
        assert(smallTree.remove("C"));
        assert(smallTree.empty());
    }

    cout << "Test 20 passed: Delete all nodes\n";
    tree.clear();

    assert(tree.empty());
    assert(tree.inOrder().empty());
    assert(tree.insert("New Road", 100));
    assert(tree.search("New Road") == 100);
    cout << "Test 21 passed: Clear and reuse\n";

    static_assert(!is_copy_constructible<BST>::value);
    static_assert(!is_copy_assignable<BST>::value);

    cout << "Test 22 passed: Copying disabled\n";
    cout << "\nAll 22 BST tests passed!\n";

    return 0;
}