#include <iostream>
#include <cassert>
#include <algorithm>
#include "../server/ds/heap.h"

using namespace std;

struct ExpiryEntry{
    int hazardId;
    long long expiresAt;
};

struct ExpiryCompare{
    bool operator()(const ExpiryEntry& a, const ExpiryEntry& b) const{
        return a.expiresAt > b.expiresAt;
    }
};

struct ZoneEntry{
    int zoneId;
    int risk;
};

struct ZoneCompare{
    bool operator()(const ZoneEntry& a, const ZoneEntry& b) const{
        return a.risk < b.risk;
    }
};

int main(){

    Heap<int> h;
    assert(h.empty());
    assert(h.size() == 0);
    cout << "Test 1 passed: Empty heap\n";

    h.push(10);
    h.push(30);
    h.push(20);
    assert(h.size() == 3);
    assert(h.top() == 30);
    cout << "Test 2 passed: Push\n";

    assert(h.pop());
    assert(h.top() == 20);
    assert(h.pop());
    assert(h.top() == 10);
    assert(h.pop());
    assert(h.empty());
    cout << "Test 3 passed: Max heap order\n";

    assert(h.pop() == false);
    cout << "Test 4 passed: Empty pop\n";

    bool caught = false;
    try{
        h.top();
    }
    catch(const underflow_error&){
        caught = true;
    }
    assert(caught);
    cout << "Test 5 passed: Empty top\n";

    Heap<int, greater<int>> minHeap;
    minHeap.push(30);
    minHeap.push(10);
    minHeap.push(20);

    assert(minHeap.top() == 10);
    minHeap.pop();
    assert(minHeap.top() == 20);
    minHeap.pop();
    assert(minHeap.top() == 30);
    minHeap.pop();
    assert(minHeap.empty());
    cout << "Test 6 passed: Min heap order\n";

    vector<int> values = {10, 30, 20, 5, 40, 15};
    Heap<int> bulkMax(values);

    vector<int> expected = values;
    sort(expected.begin(), expected.end(), greater<int>());

    for(int value : expected){
        assert(bulkMax.top() == value);
        bulkMax.pop();
    }
    assert(bulkMax.empty());
    cout << "Test 7 passed: Bulk max heap\n";

    Heap<int, greater<int>> bulkMin(values);

    sort(expected.begin(), expected.end());

    for(int value : expected){
        assert(bulkMin.top() == value);
        bulkMin.pop();
    }
    assert(bulkMin.empty());
    cout << "Test 8 passed: Bulk min heap\n";

    Heap<int> duplicates;
    duplicates.push(20);
    duplicates.push(20);
    duplicates.push(10);

    assert(duplicates.top() == 20);
    duplicates.pop();
    assert(duplicates.top() == 20);
    duplicates.pop();
    assert(duplicates.top() == 10);
    cout << "Test 9 passed: Duplicate values\n";

    h.push(10);
    h.push(20);
    h.clear();

    assert(h.empty());
    assert(h.size() == 0);

    h.push(50);
    assert(h.top() == 50);
    cout << "Test 10 passed: Clear and reuse\n";

    Heap<ExpiryEntry, ExpiryCompare> expiryHeap;
    expiryHeap.push({101, 5000});
    expiryHeap.push({102, 2000});
    expiryHeap.push({103, 7000});
    expiryHeap.push({104, 3000});
    assert(expiryHeap.top().hazardId == 102);
    expiryHeap.pop();
    assert(expiryHeap.top().hazardId == 104);
    expiryHeap.pop();
    assert(expiryHeap.top().hazardId == 101);
    expiryHeap.pop();
    assert(expiryHeap.top().hazardId == 103);
    cout << "Test 11 passed: Hazard expiry comparator\n";

    Heap<ZoneEntry, ZoneCompare> zoneHeap;

    zoneHeap.push({1, 40});
    zoneHeap.push({2, 90});
    zoneHeap.push({3, 20});
    zoneHeap.push({4, 65});

    assert(zoneHeap.top().zoneId == 2);
    zoneHeap.pop();
    assert(zoneHeap.top().zoneId == 4);
    zoneHeap.pop();
    assert(zoneHeap.top().zoneId == 1);
    zoneHeap.pop();
    assert(zoneHeap.top().zoneId == 3);
    cout << "Test 12 passed: Hot zones comparator\n";

    Heap<ExpiryEntry, ExpiryCompare> staleHeap;

    staleHeap.push({101, 2000});

    long long currentExpiry = 5000;
    staleHeap.push({101, currentExpiry});

    ExpiryEntry oldEntry = staleHeap.top();
    staleHeap.pop();

    assert(oldEntry.expiresAt != currentExpiry);
    assert(staleHeap.top().expiresAt == currentExpiry);
    cout << "Test 13 passed: Simulated stale expiry\n";

    vector<int> emptyValues;
    Heap<int> emptyHeap(emptyValues);
    assert(emptyHeap.empty());
    cout << "Test 14 passed: Empty vector construction\n";
    cout << "\nAll 14 heap tests passed!\n";

    return 0;
}