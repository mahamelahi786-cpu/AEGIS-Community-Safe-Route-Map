#include <iostream>
#include <cassert>
#include "server/places/place_store.h"
using namespace std;

int main(){

    PlaceStore store;

    assert(store.empty());
    assert(store.size() == 0);

    cout << "Empty PlaceStore test passed!" << endl;

    string err;

    if(!store.load("data/places.bin", err)){
        cerr << err << endl;
        return 1;
    }

    assert(!store.empty());
    assert(store.size() == 45);

    cout << "Places loading test passed!" << endl;
    cout << "Total places: " << store.size() << endl;

    assert(!store.load("data/nonexistent_places.bin", err));
    assert(store.size() == 45);

    cout << "Failed reload preservation test passed!" << endl;

    const PlaceRec* place = store.getPlace(33);

    assert(place != nullptr);
    assert(string(place->name) == "Liberty Market");
    assert(place->parentId == 9);
    assert(place->kind == 4);
    assert(place->x == 2);
    assert(place->y == 3);

    assert(store.getPlace(-1) == nullptr);
    assert(store.getPlace(999) == nullptr);

    cout << "Place searching tests passed!" << endl;

    assert(store.countByKind(1) == 1);
    assert(store.countByKind(2) == 8);
    assert(store.countByKind(3) == 24);
    assert(store.countByKind(4) == 12);
    assert(store.countByKind(5) == 0);
    cout << "Place count tests passed!" << endl;
    assert(store.validateHierarchy(err));
    cout << "Hierarchy validation passed!" << endl; 
    assert(store.validateDuplicates(err));
    cout << "Duplicate validation passed!" << endl;
    
    Grid grid;
    assert(!store.validateGrid(grid, err));
    if(!grid.load("data/map.bin", err)){
        cerr << err << endl;
        return 1;
    }
    assert(store.validateGrid(grid, err));
    cout << "Grid consistency validation passed!" << endl;
    AreaTree tree;

    assert(store.buildAreaTree(tree, err));

    assert(tree.preOrder().size() == 45);
    assert(tree.postOrder().size() == 45);
    assert(tree.levelOrder().size() == 45);

    assert(tree.getChildren(0).size() == 8);
    assert(tree.getChildren(1).size() == 3);

    assert(tree.getName(33) == "Liberty Market");
    assert(tree.getType(33) == "landmark");

    assert(tree.contains(44));
    assert(!tree.contains(999));

    cout << "AreaTree integration passed!" << endl;
    BST bst;

    assert(store.buildBST(bst, err));

    assert(bst.inOrder().size() == 36);

    assert(bst.search("Liberty Market") == 33);
    assert(bst.search("LIBERTY MARKET") == 33);
    assert(bst.search("Liberty Road") == 9);

    assert(bst.search("Liberty Zone") == -1);
    assert(bst.search("AEGIS CITY") == -1);

    cout << "BST integration passed!" << endl;
    vector<string> suggestions = bst.prefixSearch("liberty");

    assert(suggestions.size() == 3);
    assert(suggestions[0] == "Liberty Avenue");
    assert(suggestions[1] == "Liberty Market");
    assert(suggestions[2] == "Liberty Road");

    cout << "Prefix search integration passed!" << endl;

    for(const string& name : suggestions){
        cout << name << endl;
    }

    // invalid dataset testing
    const string testPath = "/tmp/aegis_invalid_places.bin";
    filesystem::remove(testPath);
    {
        FixedFile<PlaceRec> invalidFile;
        assert(invalidFile.open(testPath, err));
        PlaceRec city = *store.getPlace(0);

        assert(invalidFile.append(city));
        assert(invalidFile.append(city));
    }

    assert(!store.load(testPath, err));
    assert(err == "Duplicate place ID");
    assert(store.size() == 45);

    filesystem::remove(testPath);

    cout << "Duplicate ID rejection passed!" << endl;

    //invalid testing
    {
        FixedFile<PlaceRec> invalidFile;
        assert(invalidFile.open(testPath, err));
        PlaceRec city = *store.getPlace(0);
        PlaceRec zone = *store.getPlace(1);
        zone.parentId = 999;

        assert(invalidFile.append(city));
        assert(invalidFile.append(zone));
    }

    assert(!store.load(testPath, err));
    assert(err == "Parent place does not exist");
    assert(store.size() == 45);

    filesystem::remove(testPath);

    cout << "Invalid parent rejection passed!" << endl;
    return 0;
}