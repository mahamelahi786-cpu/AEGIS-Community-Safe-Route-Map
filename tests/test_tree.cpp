#include <iostream>
#include <cassert>
#include <vector>
#include <type_traits>
#include "../server/ds/tree.h"

using namespace std;

int main(){

    AreaTree tree;

    assert(tree.contains(0));
    assert(tree.getName(0) == "AEGIS CITY");
    assert(tree.getType(0) == "city");
    cout << "Test 1 passed: Root initialization\n";

    assert(tree.preOrder() == vector<int>({0}));
    assert(tree.postOrder() == vector<int>({0}));
    assert(tree.levelOrder() == vector<int>({0}));
    cout << "Test 2 passed: Root-only traversals\n";

    assert(tree.addChild(0, 1, "Zone 1", "zone"));
    assert(tree.addChild(0, 2, "Zone 2", "zone"));
    cout << "Test 3 passed: Zone insertion\n";

    assert(tree.addChild(1, 3, "Canal Road", "street"));
    assert(tree.addChild(1, 4, "Mall Road", "street"));
    assert(tree.addChild(2, 5, "Garden Road", "street"));
    cout << "Test 4 passed: Street insertion\n";

    assert(tree.addChild(3, 6, "Hospital", "landmark"));
    assert(tree.addChild(5, 7, "University", "landmark"));
    cout << "Test 5 passed: Landmark insertion\n";

    assert(!tree.addChild(99, 8, "Unknown", "street"));
    assert(!tree.contains(8));
    cout << "Test 6 passed: Missing parent rejected\n";

    assert(!tree.addChild(2, 3, "Duplicate", "street"));
    assert(tree.getName(3) == "Canal Road");
    cout << "Test 7 passed: Duplicate ID rejected\n";

    assert(!tree.addChild(1, 0, "Duplicate City", "city"));
    cout << "Test 8 passed: Duplicate root rejected\n";

    for(int i = 0; i <= 7; i++){
        assert(tree.contains(i));
    }
    cout << "Test 9 passed: Existing node search\n";

    assert(!tree.contains(100));
    cout << "Test 10 passed: Missing node search\n";

    assert(tree.getName(3) == "Canal Road");
    assert(tree.getName(7) == "University");
    cout << "Test 11 passed: Area names\n";

    assert(tree.getType(1) == "zone");
    assert(tree.getType(3) == "street");
    assert(tree.getType(6) == "landmark");
    cout << "Test 12 passed: Area types\n";

    assert(tree.getName(100) == "");
    assert(tree.getType(100) == "");
    assert(tree.getChildren(100).empty());
    cout << "Test 13 passed: Missing node information\n";

    assert(tree.getChildren(0) == vector<int>({1, 2}));
    assert(tree.getChildren(1) == vector<int>({3, 4}));
    assert(tree.getChildren(3) == vector<int>({6}));
    cout << "Test 14 passed: Direct children\n";

    assert(tree.getChildren(6).empty());
    assert(tree.getChildren(7).empty());
    cout << "Test 15 passed: Leaf nodes\n";

    vector<int> expectedPre = {0, 1, 3, 6, 4, 2, 5, 7};
    assert(tree.preOrder() == expectedPre);
    cout << "Test 16 passed: Pre-order traversal\n";

    vector<int> expectedPost = {6, 3, 4, 1, 7, 5, 2, 0};
    assert(tree.postOrder() == expectedPost);
    cout << "Test 17 passed: Post-order traversal\n";

    vector<int> expectedLevel = {0, 1, 2, 3, 4, 5, 6, 7};
    assert(tree.levelOrder() == expectedLevel);
    cout << "Test 18 passed: Level-order traversal\n";

    static_assert(!is_copy_constructible<AreaTree>::value);
    static_assert(!is_copy_assignable<AreaTree>::value);
    cout << "Test 19 passed: Copying disabled\n";

    {
        AreaTree largeTree;

        for(int i = 1; i <= 1000; i++){
            assert(largeTree.addChild(0, i, "Area", "zone"));
        }

        assert(largeTree.preOrder().size() == 1001);
        assert(largeTree.postOrder().size() == 1001);
        assert(largeTree.levelOrder().size() == 1001);
        assert(largeTree.getChildren(0).size() == 1000);
        assert(largeTree.contains(1000));
        assert(!largeTree.contains(1001));
    }

    cout << "Test 20 passed: Large tree and cleanup\n";
    cout << "\nAll 20 AreaTree tests passed!\n";

    return 0;
}