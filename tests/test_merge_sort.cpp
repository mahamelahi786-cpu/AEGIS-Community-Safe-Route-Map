#include <iostream>
#include <cassert>
#include <algorithm>
#include <random>
#include <string>
#include "../server/ds/merge_sort.h"

using namespace std;

struct StreetEntry{
    string name;
    int risk;
};

struct RiskCompare{
    bool operator()(const StreetEntry& a, const StreetEntry& b) const{
        return a.risk > b.risk;
    }
};

struct HazardEntry{
    int hazardId;
    int severity;
    long long reportedAt;
};

struct SeverityCompare{
    bool operator()(const HazardEntry& a, const HazardEntry& b) const{
        return a.severity > b.severity;
    }
};

struct NewestCompare{
    bool operator()(const HazardEntry& a, const HazardEntry& b) const{
        return a.reportedAt > b.reportedAt;
    }
};

int main(){

   
    vector<int> a;
    MergeSort<int>::sort(a);
    assert(a.empty());
    cout << "Test 1 passed: Empty vector\n";

    vector<int> b = {10};
    MergeSort<int>::sort(b);
    assert(b[0] == 10);
    cout << "Test 2 passed: Single element\n";

    vector<int> c = {20, 10};
    MergeSort<int>::sort(c);
    assert((c == vector<int>{10, 20}));
    cout << "Test 3 passed: Two elements\n";

    vector<int> d = {30, 10, 50, 20, 40};
    MergeSort<int>::sort(d);
    assert((d == vector<int>{10, 20, 30, 40, 50}));
    cout << "Test 4 passed: Ascending order\n";

    MergeSort<int, greater<int>>::sort(d);
    assert((d == vector<int>{50, 40, 30, 20, 10}));
    cout << "Test 5 passed: Descending order\n";

    vector<int> e = {30, 10, 30, 20, 10};
    MergeSort<int>::sort(e);
    assert((e == vector<int>{10, 10, 20, 30, 30}));
    cout << "Test 6 passed: Duplicates\n";

    vector<int> f = {-5, 10, -20, 0, 5};
    MergeSort<int>::sort(f);
    assert((f == vector<int>{-20, -5, 0, 5, 10}));
    cout << "Test 7 passed: Negative values\n";

    vector<int> g = {1, 2, 3, 4, 5};
    MergeSort<int>::sort(g);
    assert((g == vector<int>{1, 2, 3, 4, 5}));
    cout << "Test 8 passed: Already sorted\n";

    vector<int> h = {5, 4, 3, 2, 1};
    MergeSort<int>::sort(h);
    assert((h == vector<int>{1, 2, 3, 4, 5}));
    cout << "Test 9 passed: Reverse sorted\n";

    vector<int> same = {7, 7, 7, 7};
    MergeSort<int>::sort(same);
    assert((same == vector<int>{7, 7, 7, 7}));
    cout << "Test 10 passed: All equal values\n";

    vector<StreetEntry> streets = {
        {"Airport Road", 80},
        {"Canal Road", 30},
        {"Garden Road", 50},
        {"Mall Road", 80},
        {"Main Street", 10}
    };

    MergeSort<StreetEntry, RiskCompare>::sort(streets);

    assert(streets[0].name == "Airport Road");
    assert(streets[1].name == "Mall Road");
    assert(streets[2].name == "Garden Road");
    assert(streets[3].name == "Canal Road");
    assert(streets[4].name == "Main Street");

    cout << "Test 11 passed: Stable street risk sorting\n";

    vector<HazardEntry> hazards = {
        {101, 3, 1000},
        {102, 5, 2000},
        {103, 1, 3000},
        {104, 5, 4000}
    };

    MergeSort<HazardEntry, SeverityCompare>::sort(hazards);
    assert(hazards[0].hazardId == 102);
    assert(hazards[1].hazardId == 104);
    assert(hazards[2].hazardId == 101);
    assert(hazards[3].hazardId == 103);

    cout << "Test 12 passed: Stable severity sorting\n";

    MergeSort<HazardEntry, NewestCompare>::sort(hazards);

    assert(hazards[0].hazardId == 104);
    assert(hazards[1].hazardId == 103);
    assert(hazards[2].hazardId == 102);
    assert(hazards[3].hazardId == 101);

    cout << "Test 13 passed: Newest hazard sorting\n";

    mt19937 rng(42);
    uniform_int_distribution<int> sizeDist(0, 200);
    uniform_int_distribution<int> valueDist(-50, 50);

    for(int test = 0; test < 1000; test++){

        int n = sizeDist(rng);
        vector<int> actual(n);

        for(int i = 0; i < n; i++){
            actual[i] = valueDist(rng);
        }

        vector<int> expected = actual;

        MergeSort<int>::sort(actual);
        stable_sort(expected.begin(), expected.end());

        assert(actual == expected);
    }

    cout << "Test 14 passed: 1000 random arrays\n";

    cout << "\nAll 14 merge sort tests passed!\n";

    return 0;
}