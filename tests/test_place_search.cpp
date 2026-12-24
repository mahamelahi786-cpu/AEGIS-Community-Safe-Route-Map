
#include <iostream>
#include <cassert>
#include <vector>
#include "server/places/place_search.h"

using namespace std;

int main(){

    PlaceStore places;
    BST bst;
    string err;
    vector<PlaceSuggestion> suggestions;

    assert(places.load("data/places.bin", err));
    assert(places.buildBST(bst, err));

    cout << "Test 1 passed: BST search setup\n";

    assert(searchPlaces(bst, places, "Liberty Market", suggestions, err));
    assert(suggestions.size() == 1);
    assert(suggestions[0].id == 33);
    assert(suggestions[0].name == "Liberty Market");

    cout << "Test 2 passed: Exact landmark search\n";

    assert(suggestions[0].kind == 4);
    assert(suggestions[0].x == 2);
    assert(suggestions[0].y == 3);
    assert(suggestions[0].parentId == 9);

    cout << "Test 3 passed: Correct landmark details\n";

    assert(searchPlaces(bst, places, "LIBERTY MARKET", suggestions, err));
    assert(suggestions.size() == 1);
    assert(suggestions[0].id == 33);

    cout << "Test 4 passed: Case insensitive search\n";

    assert(searchPlaces(bst, places, "LiBeRtY", suggestions, err));
    assert(suggestions.size() == 3);

    cout << "Test 5 passed: Prefix search\n";

    assert(suggestions[0].name == "Liberty Avenue");
    assert(suggestions[1].name == "Liberty Market");
    assert(suggestions[2].name == "Liberty Road");

    cout << "Test 6 passed: Alphabetical results\n";

    assert(searchPlaces(bst, places, "Liberty Road", suggestions, err));
    assert(suggestions.size() == 1);
    assert(suggestions[0].id == 9);
    assert(suggestions[0].kind == 3);

    cout << "Test 7 passed: Street search\n";

    assert(searchPlaces(bst, places, "AEGIS CITY", suggestions, err));
    assert(suggestions.empty());

    cout << "Test 8 passed: City excluded from search\n";

    assert(searchPlaces(bst, places, "Liberty Zone", suggestions, err));
    assert(suggestions.empty());

    cout << "Test 9 passed: Zone excluded from search\n";

    assert(searchPlaces(bst, places, "nonexistent123", suggestions, err));
    assert(suggestions.empty());

    cout << "Test 10 passed: Unknown place search\n";

    assert(searchPlaces(bst, places, "Liberty", suggestions, err));
    assert(!suggestions.empty());

    assert(searchPlaces(bst, places, "", suggestions, err));
    assert(suggestions.empty());

    cout << "Test 11 passed: Empty prefix clears suggestions\n";

    BST limitTree;

    for(int i = 9; i <= 20; i++){
        assert(limitTree.insert("TestPlace" + to_string(i), i));
    }

    assert(searchPlaces(limitTree, places, "TestPlace", suggestions, err));
    assert(suggestions.size() == 10);

    cout << "Test 12 passed: Maximum 10 results\n";

    Grid grid;

    assert(grid.load("data/map.bin", err));

    vector<string> names = bst.inOrder();

    for(const string& name : names){
        assert(searchPlaces(bst, places, name, suggestions, err));
        assert(!suggestions.empty());

        for(const PlaceSuggestion& suggestion : suggestions){
            assert(grid.isTraversable(suggestion.x, suggestion.y));
        }
    }

    cout << "Test 13 passed: Search results have valid route coordinates\n";

    PlaceStore emptyPlaces;

    assert(!searchPlaces(bst, emptyPlaces, "Liberty", suggestions, err));

    cout << "Test 14 passed: Empty PlaceStore rejected\n";

    BST invalidBST;

    assert(invalidBST.insert("Invalid Place", 999));
    assert(!searchPlaces(invalidBST, places, "Invalid", suggestions, err));

    cout << "Test 15 passed: Invalid place reference rejected\n";

    cout << "\nAll 15 place search tests passed!\n";

    return 0;
}
