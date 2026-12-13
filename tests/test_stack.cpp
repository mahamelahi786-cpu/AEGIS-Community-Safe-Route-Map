#include <iostream>
#include <cassert>
#include "../server/ds/stack.h"
using namespace std;

int main(){

    Stack<int> s;
    assert(s.empty());
    assert(s.size() == 0);
    cout << "Test 1 passed: Empty stack" << endl;

    s.push(101);
    s.push(102);
    s.push(103);

    assert(s.size() == 3);
    assert(s.top() == 103);
    cout << "Test 2 passed: Push and top" << endl;

    assert(s.pop());
    assert(s.top() == 102);
    assert(s.size() == 2);
    cout << "Test 3 passed: LIFO and pop" << endl;

    Stack<int> emptyStack;
    assert(emptyStack.pop() == false);
    cout << "Test 4 passed: Empty pop" << endl;

    bool exceptionCaught = false;

    try{
        emptyStack.top();
    }
    catch(const std::underflow_error&){
        exceptionCaught = true;
    }

    assert(exceptionCaught);
    cout << "Test 5 passed: Empty top" << endl;

    Stack<int> largeStack;

    for(int i = 1; i <= 100; i++){
        largeStack.push(i);
    }

    assert(largeStack.size() == 100);

    for(int i = 100; i >= 1; i--){
        assert(largeStack.top() == i);
        assert(largeStack.pop());
    }

    assert(largeStack.empty());
    cout << "Test 6 passed: Dynamic resizing" << endl;

    Stack<int> copied(s);
    copied.push(999);

    assert(copied.top() == 999);
    assert(s.top() == 102);
    assert(s.size() == 2);
    cout << "Test 7 passed: Copy constructor" << endl;

    Stack<int> assigned;
    assigned.push(500);
    assigned = s;
    assigned.pop();

    assert(assigned.top() == 101);
    assert(s.top() == 102);
    cout << "Test 8 passed: Copy assignment" << endl;
    s = s;
    assert(s.size() == 2);
    assert(s.top() == 102);
    cout << "Test 9 passed: Self-assignment" << endl;

    cout << "\nAll stack tests passed!" << endl;

    return 0;
}