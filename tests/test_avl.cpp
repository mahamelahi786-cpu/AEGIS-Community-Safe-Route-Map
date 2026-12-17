#include <iostream>
#include <cassert>
#include <vector>
#include <algorithm>
#include <random>
#include "server/ds/avl.h"

using namespace std;

int main(){

    AVLTree tree;

    assert(tree.empty());
    assert(tree.height() == 0);
    assert(tree.isBalanced());
    cout << "Test 1: Empty tree passed\n";

    assert(tree.insert(1, 50));
    assert(!tree.empty());
    assert(tree.height() == 1);
    assert(tree.contains(1, 50));
    cout << "Test 2: Single insertion passed\n";

    assert(!tree.insert(1, 50));
    assert(tree.height() == 1);
    cout << "Test 3: Duplicate rejection passed\n";

    assert(!tree.insert(0, 100));
    cout << "Test 4: Invalid user ID passed\n";

    assert(!tree.contains(2, 50));
    assert(!tree.contains(1, 60));
    cout << "Test 5: Search passed\n";

    tree.clear();

    tree.insert(1, 30);
    tree.insert(2, 20);
    tree.insert(3, 10);

    assert(tree.height() == 2);
    assert(tree.isBalanced());
    assert(tree.topUsers() == vector<uint32_t>({1, 2, 3}));
    cout << "Test 6: LL rotation passed\n";

    tree.clear();

    tree.insert(1, 10);
    tree.insert(2, 20);
    tree.insert(3, 30);

    assert(tree.height() == 2);
    assert(tree.isBalanced());
    assert(tree.topUsers() == vector<uint32_t>({3, 2, 1}));
    cout << "Test 7: RR rotation passed\n";

    tree.clear();

    tree.insert(1, 30);
    tree.insert(2, 10);
    tree.insert(3, 20);

    assert(tree.height() == 2);
    assert(tree.isBalanced());
    assert(tree.topUsers() == vector<uint32_t>({1, 3, 2}));
    cout << "Test 8: LR rotation passed\n";

    tree.clear();

    tree.insert(1, 10);
    tree.insert(2, 30);
    tree.insert(3, 20);

    assert(tree.height() == 2);
    assert(tree.isBalanced());
    assert(tree.topUsers() == vector<uint32_t>({2, 3, 1}));
    cout << "Test 9: RL rotation passed\n";

    tree.clear();

    tree.insert(1, 50);
    tree.insert(2, 50);
    tree.insert(3, 50);

    assert(tree.contains(1, 50));
    assert(tree.contains(2, 50));
    assert(tree.contains(3, 50));
    assert(tree.isBalanced());
    assert(tree.topUsers() == vector<uint32_t>({1, 2, 3}));
    cout << "Test 10: Equal reputation passed\n";

    tree.clear();

    tree.insert(1, -10);
    tree.insert(2, 0);
    tree.insert(3, 20);

    assert(tree.topUsers() == vector<uint32_t>({3, 2, 1}));
    cout << "Test 11: Negative reputation passed\n";

    assert(tree.topUsers(2) == vector<uint32_t>({3, 2}));
    assert(tree.topUsers(0).empty());
    assert(tree.topUsers(100).size() == 3);
    cout << "Test 12: Leaderboard limit passed\n";

    tree.clear();

    assert(tree.empty());
    assert(tree.height() == 0);
    assert(tree.topUsers().empty());
    assert(tree.isBalanced());
    cout << "Test 13: Clear tree passed\n";

    for(uint32_t i = 1; i <= 1000; i++){
        assert(tree.insert(i, i));
    }

    assert(tree.isBalanced());
    assert(tree.height() <= 15);
    assert(tree.topUsers(3) == vector<uint32_t>({1000, 999, 998}));
    cout << "Test 14: Sorted insertions passed\n";

    tree.clear();

    mt19937 generator(42);
    uniform_int_distribution<int> distribution(-1000, 1000);

    vector<pair<int, uint32_t>> expected;

    for(uint32_t i = 1; i <= 10000; i++){
        int rep = distribution(generator);

        assert(tree.insert(i, rep));
        expected.push_back({rep, i});

        assert(tree.isBalanced());
    }

    for(const auto& entry : expected){
        assert(tree.contains(entry.second, entry.first));
    }

    assert(tree.height() <= 20);

    sort(expected.begin(), expected.end(), [](const auto& a, const auto& b){
        if(a.first != b.first){
            return a.first > b.first;
        }
        return a.second < b.second;
    });
    vector<uint32_t> actual = tree.topUsers(10000);

    assert(actual.size() == expected.size());

    for(size_t i = 0; i < expected.size(); i++){
        assert(actual[i] == expected[i].second);
    }

    cout << "Test 15: 10000 random insertions passed\n";

        tree.clear();

    assert(!tree.remove(1, 50));
    assert(tree.empty());
    cout << "Test 16: Empty tree deletion passed\n";

    tree.insert(1, 50);
    assert(tree.remove(1, 50));
    assert(tree.empty());
    assert(tree.height() == 0);
    cout << "Test 17: Single node deletion passed\n";

    tree.insert(1, 50);
    tree.insert(2, 30);
    tree.insert(3, 70);

    assert(tree.remove(2, 30));
    assert(!tree.contains(2, 30));
    assert(tree.isBalanced());
    assert(tree.topUsers() == vector<uint32_t>({3, 1}));
    cout << "Test 18: Leaf deletion passed\n";

    tree.clear();

    tree.insert(1, 50);
    tree.insert(2, 30);
    tree.insert(3, 70);
    tree.insert(4, 20);

    assert(tree.remove(2, 30));
    assert(!tree.contains(2, 30));
    assert(tree.contains(4, 20));
    assert(tree.isBalanced());
    cout << "Test 19: One child deletion passed\n";

    tree.clear();

    tree.insert(1, 50);
    tree.insert(2, 30);
    tree.insert(3, 70);
    tree.insert(4, 60);
    tree.insert(5, 80);

    assert(tree.remove(1, 50));
    assert(!tree.contains(1, 50));
    assert(tree.isBalanced());
    assert(tree.topUsers() == vector<uint32_t>({5, 3, 4, 2}));
    cout << "Test 20: Two children deletion passed\n";

    assert(!tree.remove(99, 100));
    assert(!tree.remove(2, 100));
    assert(tree.isBalanced());
    cout << "Test 21: Missing entry deletion passed\n";

    tree.clear();

    tree.insert(1, 50);
    tree.insert(2, 50);
    tree.insert(3, 50);

    assert(tree.remove(2, 50));
    assert(!tree.contains(2, 50));
    assert(tree.contains(1, 50));
    assert(tree.contains(3, 50));
    assert(tree.isBalanced());
    cout << "Test 22: Equal reputation deletion passed\n";

    tree.clear();

    tree.insert(1, 30);
    tree.insert(2, 20);
    tree.insert(3, 40);
    tree.insert(4, 10);
    tree.insert(5, 25);

    assert(tree.remove(3, 40));
    assert(tree.isBalanced());
    assert(tree.height() == 3);
    assert(tree.topUsers() == vector<uint32_t>({1, 5, 2, 4}));
    cout << "Test 23: Right rotation after deletion passed\n";

    tree.clear();

    tree.insert(1, 30);
    tree.insert(2, 20);
    tree.insert(3, 40);
    tree.insert(4, 35);
    tree.insert(5, 50);

    assert(tree.remove(2, 20));
    assert(tree.isBalanced());
    assert(tree.height() == 3);
    assert(tree.topUsers() == vector<uint32_t>({5, 3, 4, 1}));
    cout << "Test 24: Left rotation after deletion passed\n";

    tree.clear();

    tree.insert(1, 50);
    tree.insert(2, 40);
    tree.insert(3, 60);

    assert(tree.remove(1, 50));
    assert(tree.insert(1, 80));
    assert(!tree.contains(1, 50));
    assert(tree.contains(1, 80));
    assert(tree.topUsers() == vector<uint32_t>({1, 3, 2}));
    assert(tree.isBalanced());
    cout << "Test 25: Reputation update passed\n";

    tree.clear();

    for(uint32_t i = 1; i <= 1000; i++){
        assert(tree.insert(i, i));
    }

    for(uint32_t i = 1; i <= 1000; i++){
        assert(tree.remove(i, i));
        assert(!tree.contains(i, i));
        assert(tree.isBalanced());
    }

    assert(tree.empty());
    assert(tree.height() == 0);
    cout << "Test 26: Sequential deletions passed\n";
    tree.clear();
    for(const auto& entry : expected){
        assert(tree.insert(entry.second, entry.first));
    }

    shuffle(expected.begin(), expected.end(), generator);

    for(size_t i = 0; i < expected.size(); i++){
        assert(tree.remove(expected[i].second, expected[i].first));
        assert(!tree.contains(expected[i].second, expected[i].first));
        assert(tree.isBalanced());
    }

    assert(tree.empty());
    assert(tree.height() == 0);
    assert(tree.topUsers().empty());

    cout << "Test 27: 10000 random deletions passed\n";
    cout << "\nAll 27 AVL tests passed!\n";

    return 0;
}