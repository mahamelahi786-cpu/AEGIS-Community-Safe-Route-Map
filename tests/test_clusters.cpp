#include <iostream>
#include <cassert>
#include <filesystem>
#include <cstdlib>
#include <set>
#include "server/algo/clusters.h"

using namespace std;

int main(){
    string err;
    char tempPath[] = "/tmp/aegis_clusters_XXXXXX";
    char* directory = mkdtemp(tempPath);

    assert(directory != nullptr);

    string folder = directory;
    string path = folder + "/map.bin";

    {
        FixedFile<MapCell> file;
        assert(file.open(path, err, 5 * 65536 + 5));

        for(int y = 0; y < 5; y++){
            for(int x = 0; x < 5; x++){
                MapCell cell{};

                cell.terrain = 1;
                cell.zoneId = 1;
                cell.streetId = 9;

                assert(file.append(cell));
            }
        }
    }

    Grid emptyGrid;

    assert(findHazardClusters(emptyGrid).empty());

    cout << "Test 1 passed: Empty grid" << endl;

    Grid grid;

    assert(grid.load(path, err));

    assert(findHazardClusters(grid).empty());

    cout << "Test 2 passed: No risky cells" << endl;

    assert(grid.setRisk(1, 1, 3));

    vector<HazardCluster> clusters = findHazardClusters(grid);

    assert(clusters.size() == 1);
    assert(clusters[0].id == 1);
    assert(clusters[0].size == 1);
    assert(clusters[0].totalRisk == 3);
    assert(clusters[0].cells[0] == make_pair(1, 1));

    cout << "Test 3 passed: Single risky cell" << endl;

    assert(grid.setRisk(1, 1, 1));

    clusters = findHazardClusters(grid);

    assert(clusters.size() == 1);
    assert(clusters[0].totalRisk == 1);

    cout << "Test 4 passed: Minimum risk included" << endl;

    assert(grid.setRisk(2, 1, 4));

    clusters = findHazardClusters(grid);

    assert(clusters.size() == 1);
    assert(clusters[0].size == 2);

    cout << "Test 5 passed: Horizontal connection" << endl;

    assert(grid.setRisk(2, 2, 5));

    clusters = findHazardClusters(grid);

    assert(clusters.size() == 1);
    assert(clusters[0].size == 3);

    cout << "Test 6 passed: Vertical connection" << endl;

    assert(clusters[0].totalRisk == 10);

    cout << "Test 7 passed: Total cluster risk" << endl;

    assert(clusters[0].minX == 1);
    assert(clusters[0].minY == 1);
    assert(clusters[0].maxX == 2);
    assert(clusters[0].maxY == 2);

    cout << "Test 8 passed: Correct bounding box" << endl;

    assert(grid.setRisk(1, 2, 2));

    clusters = findHazardClusters(grid);

    set<pair<int, int>> uniqueCells(
        clusters[0].cells.begin(),
        clusters[0].cells.end()
    );

    assert(clusters.size() == 1);
    assert(clusters[0].size == 4);
    assert(clusters[0].cells.size() == 4);
    assert(uniqueCells.size() == 4);
    assert(uniqueCells.count({1, 1}) == 1);
    assert(uniqueCells.count({2, 1}) == 1);
    assert(uniqueCells.count({1, 2}) == 1);
    assert(uniqueCells.count({2, 2}) == 1);
    assert(clusters[0].totalRisk == 12);

    cout << "Test 9 passed: No duplicate cluster cells" << endl;

    assert(grid.setRisk(3, 3, 6));

    clusters = findHazardClusters(grid);

    assert(clusters.size() == 2);
    assert(clusters[0].size == 4);
    assert(clusters[1].size == 1);

    cout << "Test 10 passed: Diagonal cells stay separate" << endl;

    assert(grid.setRisk(4, 0, 7));

    clusters = findHazardClusters(grid);

    assert(clusters.size() == 3);

    for(size_t i = 0; i < clusters.size(); i++){
        assert(clusters[i].id == static_cast<int>(i + 1));
    }

    cout << "Test 11 passed: Three separate clusters" << endl;

    assert(grid.setRisk(3, 2, 2));

    clusters = findHazardClusters(grid);

    assert(clusters.size() == 2);

    bool merged = false;

    for(const auto& cluster : clusters){
        if(cluster.size == 6){
            assert(cluster.totalRisk == 20);
            assert(cluster.minX == 1);
            assert(cluster.minY == 1);
            assert(cluster.maxX == 3);
            assert(cluster.maxY == 3);

            merged = true;
        }
    }

    assert(merged);

    cout << "Test 12 passed: Clusters merge" << endl;

    assert(grid.setRisk(3, 2, 0));

    clusters = findHazardClusters(grid);

    assert(clusters.size() == 3);

    cout << "Test 13 passed: Cluster splits" << endl;

    string blockedPath = folder + "/blocked.bin";

    {
        FixedFile<MapCell> file;
        assert(file.open(blockedPath, err, 5 * 65536 + 5));

        for(int y = 0; y < 5; y++){
            for(int x = 0; x < 5; x++){
                MapCell cell{};

                cell.terrain = (x == 2) ? 0 : 1;
                cell.zoneId = 1;
                cell.streetId = (x == 2) ? 0 : 9;

                assert(file.append(cell));
            }
        }
    }

    Grid blockedGrid;

    assert(blockedGrid.load(blockedPath, err));

    for(int y = 0; y < 5; y++){
        for(int x = 0; x < 5; x++){
            if(blockedGrid.isTraversable(x, y)){
                assert(blockedGrid.setRisk(x, y, 2));
            }
        }
    }

    assert(!blockedGrid.setRisk(2, 2, 5));

    clusters = findHazardClusters(blockedGrid);

    assert(clusters.size() == 2);
    assert(clusters[0].size == 10);
    assert(clusters[1].size == 10);
    assert(clusters[0].totalRisk == 20);
    assert(clusters[1].totalRisk == 20);

    cout << "Test 14 passed: Buildings separate clusters" << endl;

    for(int y = 0; y < 5; y++){
        for(int x = 0; x < 5; x++){
            assert(grid.setRisk(x, y, 3));
        }
    }

    clusters = findHazardClusters(grid);

    assert(clusters.size() == 1);
    assert(clusters[0].size == 25);
    assert(clusters[0].cells.size() == 25);
    assert(clusters[0].totalRisk == 75);
    assert(clusters[0].minX == 0);
    assert(clusters[0].minY == 0);
    assert(clusters[0].maxX == 4);
    assert(clusters[0].maxY == 4);

    cout << "Test 15 passed: Entire grid risky" << endl;

    filesystem::remove_all(folder);

    cout << "\nAll 15 clustering tests passed!" << endl;

    return 0;
}