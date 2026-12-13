#include <iostream>
#include <cassert>
#include <vector>
#include "../server/ds/linked_list.h"

using namespace std;

int main(){

    DoublyLinkedList<int> list;
    assert(list.empty());
    assert(list.size() == 0);
    cout << "Test 1 passed: Empty list\n";

    list.push_back(101);
    list.push_back(102);
    list.push_back(103);

    assert(list.size() == 3);
    cout << "Test 2 passed: Push back\n";

    list.push_front(100);

    assert(*list.begin() == 100);
    assert(list.size() == 4);
    cout << "Test 3 passed: Push front\n";

    vector<int> forward;

    for (int item : list){
        forward.push_back(item);
    }

    assert((forward == vector<int>{100,101,102,103}));
    cout << "Test 4 passed: Forward traversal\n";

    vector<int> backward;

    for (auto it = list.rbegin(); it != list.rend(); it++){
        backward.push_back(*it);
    }

    assert((backward == vector<int>{103,102,101,100}));
    cout << "Test 5 passed: Backward traversal\n";

    assert(list.contains(102));
    assert(!list.contains(999));
    cout << "Test 6 passed: Searching\n";

    assert(list.remove(102));
    assert(!list.contains(102));
    assert(list.size() == 3);
    cout << "Test 7 passed: Remove middle\n";

    assert(list.remove(100));
    assert(*list.begin() == 101);
    cout << "Test 8 passed: Remove head\n";

    assert(list.remove(103));
    assert(*list.rbegin() == 101);
    cout << "Test 9 passed: Remove tail\n";

    assert(!list.remove(999));
    cout << "Test 10 passed: Remove missing value\n";

    list.push_back(104);
    list.push_back(105);

    auto it = list.begin();
    it++;

    auto next = list.erase(it);

    assert(!list.contains(104));
    assert(*next == 105);
    assert(list.size() == 2);
    cout << "Test 11 passed: Iterator removal\n";

    assert(list.contains_if([](int value){
        return value > 102;
    }));

    assert(!list.contains_if([](int value){
        return value > 999;
    }));

    cout << "Test 12 passed: Condition searching\n";

    DoublyLinkedList<int> copy = list;
    copy.push_back(200);

    assert(copy.contains(200));
    assert(!list.contains(200));
    cout << "Test 13 passed: Independent copy\n";

    list.clear();

    assert(list.empty());
    assert(list.size() == 0);
    cout << "Test 14 passed: Clear list\n";

    assert(!list.remove(101));
    assert(!list.contains(101));
    assert(list.begin() == list.end());
    assert(list.rbegin() == list.rend());

    cout << "Test 15 passed: Empty list operations\n";

    struct History{
    int userId;
    int action;
    };

    DoublyLinkedList<History> history;

    history.push_back({10, 1});
    history.push_back({20, 2});

    assert(history.contains_if([](const History& item){
        return item.userId == 10 && item.action == 1;
    }));

    assert(!history.contains_if([](const History& item){
        return item.userId == 20 && item.action == 1;
    }));

    cout << "Test 16 passed: Hazard history simulation\n";
    cout << "\nAll linked list tests passed!\n";
    return 0;
}