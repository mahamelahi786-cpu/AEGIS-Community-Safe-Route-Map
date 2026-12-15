#include <iostream>
#include <cassert>
#include <filesystem>
#include <fstream>
#include <cstdlib>
#include "server/hazard/hazard_store.h"
using namespace std;


HazardRec makeHazard(uint32_t id, int x, int y, int type){
    HazardRec hazard{};
    hazard.id = id;
    hazard.reporterId = 1;
    hazard.x = x;
    hazard.y = y;
    hazard.type = type;
    hazard.severity = 3;
    hazard.status = HAZARD_ACTIVE;
    hazard.createdAt = 100000;
    hazard.expiresAt = 186400;
    hazard.lastSeq = id;
    return hazard;
}

int main(){

    char tempDir[] = "/tmp/aegis_hazards_XXXXXX";
    assert(mkdtemp(tempDir) != nullptr);
    string path = string(tempDir) + "/hazards.bin";
    string err;
    {
        HazardStore store;

        assert(store.open(path, err));
        assert(store.empty());
        assert(store.count() == 0);
        assert(store.nextId() == 1);

        cout << "Empty store test passed!" << endl;

        HazardRec h1 = makeHazard(1, 2, 3, POTHOLE);

        assert(store.append(h1));
        assert(!store.empty());
        assert(store.count() == 1);
        assert(store.nextId() == 2);

        cout << "Append hazard test passed!" << endl;
        HazardRec result{};

        assert(store.get(1, result));

        assert(result.id == 1);
        assert(result.x == 2);
        assert(result.y == 3);
        assert(result.type == POTHOLE);
        assert(result.severity == 3);

        cout << "Retrieve hazard test passed!" << endl;

        assert(!store.get(0, result));
        assert(!store.get(99, result));

        cout << "Invalid ID tests passed!" << endl;

        assert(!store.append(h1));

        HazardRec skipped = makeHazard(5, 2, 4, ACCIDENT);

        assert(!store.append(skipped));
        assert(store.count() == 1);

        cout << "Duplicate and skipped ID tests passed!" << endl;
        HazardRec invalid = makeHazard(2, 2, 4, ACCIDENT);

        invalid.type = 9;
        assert(!store.append(invalid));

        invalid.type = ACCIDENT;
        invalid.status = 9;
        assert(!store.append(invalid));

        invalid.status = HAZARD_ACTIVE;
        invalid.severity = 0;
        assert(!store.append(invalid));

        invalid.severity = 3;
        invalid.reporterId = 0;
        assert(!store.append(invalid));

        invalid.reporterId = 1;
        invalid.expiresAt = 99999;
        assert(!store.append(invalid));

        assert(store.count() == 1);

        cout << "Invalid record tests passed!" << endl;

        h1.confirms = 2;
        h1.expiresAt = 200000;
        h1.lastSeq = 3;

        assert(store.update(h1));
        assert(store.get(1, result));

        assert(result.confirms == 2);
        assert(result.expiresAt == 200000);
        assert(result.lastSeq == 3);

        cout << "Update hazard test passed!" << endl;

        HazardRec changed = h1;

        changed.x = 7;
        assert(!store.update(changed));

        changed = h1;
        changed.reporterId = 2;
        assert(!store.update(changed));

        changed = h1;
        changed.type = FLOODING;
        assert(!store.update(changed));

        changed = h1;
        changed.severity = 5;
        assert(!store.update(changed));

        changed = h1;
        changed.createdAt = 99999;
        assert(!store.update(changed));

        cout << "Original record protection tests passed!" << endl;

        changed = h1;
        changed.lastSeq = 1;

        assert(!store.update(changed));

        assert(store.get(1, result));
        assert(result.lastSeq == 3);

        cout << "Event sequence protection test passed!" << endl;

        HazardRec h2 = makeHazard(2, 2, 3, ROAD_BLOCKAGE);
        HazardRec h3 = makeHazard(3, 7, 4, ACCIDENT);
        HazardRec h4 = makeHazard(4, 12, 5, DARK_STREET);

        assert(store.append(h2));
        assert(store.append(h3));
        assert(store.append(h4));

        assert(store.count() == 4);
        assert(store.nextId() == 5);

        cout << "Multiple hazard tests passed!" << endl;
        h3.status = HAZARD_FIXED;
        h3.resolvedAt = 150000;
        h3.lastSeq = 6;

        h4.status = HAZARD_EXPIRED;
        h4.resolvedAt = h4.expiresAt;
        h4.lastSeq = 7;

        assert(store.update(h3));
        assert(store.update(h4));

        assert(store.count() == 4);

        assert(store.get(3, result));
        assert(result.status == HAZARD_FIXED);

        assert(store.get(4, result));
        assert(result.status == HAZARD_EXPIRED);

        cout << "Resolved hazard history tests passed!" << endl;

    } 

    assert(filesystem::file_size(path) == sizeof(FileHeader) + 4 * sizeof(HazardRec));
    {
        ifstream input(path, ios::binary);
        FileHeader header{};
        assert(input.read(reinterpret_cast<char*>(&header), sizeof(FileHeader)));

        assert(string(header.magic, 4) == "AEGS");
        assert(header.version == 2);
        assert(header.recordSize == sizeof(HazardRec));
        assert(header.recordCount == 4);
    }

    cout << "Binary file format test passed!" << endl;
    {
        HazardStore reopened;

        assert(reopened.open(path, err));
        assert(reopened.count() == 4);
        assert(reopened.nextId() == 5);

        HazardRec result{

        };

        assert(reopened.get(1, result));
        assert(result.confirms == 2);
        assert(result.expiresAt == 200000);
        assert(reopened.get(3, result));
        assert(result.status == HAZARD_FIXED);

        cout << "Persistence after restart test passed!" << endl;

        Grid grid;
        assert(!reopened.rebuildGrid(grid, err));
        cout << "Unloaded grid test passed!" << endl;
        assert(grid.load("data/map.bin", err));
        assert(reopened.rebuildGrid(grid, err));
        assert(grid.getActiveHazard(2, 3, POTHOLE) == 1);
        assert(grid.getActiveHazard(2, 3, ROAD_BLOCKAGE) == 2);
        assert(grid.getActiveHazard(7, 4, ACCIDENT) == 0);
        assert(grid.getActiveHazard(12, 5, DARK_STREET) == 0);
        cout << "Active hazard rebuilding test passed!" << endl;
        assert(grid.addHazard(7, 4, FLOODING, 99));
        assert(grid.setRisk(7, 4, 5));
        assert(reopened.rebuildGrid(grid, err));
        assert(grid.getActiveHazard(7, 4, FLOODING) == 0);
        assert(grid.getRisk(7, 4) == 0);
        assert(grid.getActiveHazard(2, 3, POTHOLE) == 1);
        cout << "Stale overlay clearing test passed!" << endl;
        HazardRec duplicate = makeHazard(5, 2, 3, POTHOLE);
        assert(reopened.append(duplicate));
        assert(!reopened.rebuildGrid(grid, err));
        assert(grid.getActiveHazard(2, 3, POTHOLE) == 1);
        assert(grid.getActiveHazard(2, 3, ROAD_BLOCKAGE) == 2);
        cout << "Duplicate active hazard protection test passed!" << endl;
        duplicate.status = HAZARD_FIXED;
        duplicate.resolvedAt = 150000;
        assert(reopened.update(duplicate));
        HazardRec building = makeHazard(6, 0, 0, ACCIDENT);
        assert(reopened.append(building));
        assert(!reopened.rebuildGrid(grid, err));
        assert(grid.getActiveHazard(2, 3, POTHOLE) == 1);
        cout << "Invalid hazard location test passed!" << endl;

    }
    filesystem::remove_all(tempDir);
    cout << "\nAll 18 HazardStore tests passed!" << endl;

    return 0;
}