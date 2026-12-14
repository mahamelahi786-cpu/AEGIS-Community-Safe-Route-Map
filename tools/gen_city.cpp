#include <iostream>
#include <vector>
#include <string>
#include <cstring>
#include <filesystem>
#include "server/common/records.h"
#include "server/storage/fixed_file.h"

using namespace std;

const int WIDTH = 20;
const int HEIGHT = 20;

bool isRoad(int x, int y){
    return x == 2 || x == 7 || x == 12 || x == 17 || y == 2 || y == 7 || y == 12 || y == 17;
}

int getZoneId(int x, int y){
    int zoneCol = x / 5;
    int zoneRow = y / 10;
    return zoneRow * 4 + zoneCol + 1;
}

int getStreetId(int x, int y){
    if(!isRoad(x, y)){
        return 0;
    }
    int zoneId = getZoneId(x, y);
    int base = 9 + (zoneId - 1) * 3;
    // Vertical street
    if(x == 2 || x == 7 || x == 12 || x == 17){
        return base;
    }
    // First horizontal street
    if(y == 2 || y == 12){
        return base + 1;
    }
    // Second horizontal street
    return base + 2;
}

PlaceRec makePlace(int id, int parentId, int kind, int x, int y, const string& name){

    PlaceRec place{};

    place.id = id;
    place.parentId = parentId;
    place.kind = kind;
    place.x = x;
    place.y = y;
    place.reserved = 0;

    //copying at most n characters from a source to destination buffer
    strncpy(place.name, name.c_str(), 31);
    place.name[31] = '\0';

    return place;
}

bool addLandmark(vector<MapCell>& cells, vector<PlaceRec>& places, int id, int x, int y, const string& name){

    // Check valid coordinates
    if(x < 0 || x >= WIDTH || y < 0 || y >= HEIGHT){
        return false;
    }
    int index = y * WIDTH + x;
    // Landmark must be placed on a road
    if(cells[index].terrain != 1){
        return false;
    }
    int parentId = cells[index].streetId;
    places.push_back(makePlace(id, parentId, 4, x, y, name));
    cells[index].terrain = 2;
    return true;
}

int main(){
    vector<MapCell> cells(WIDTH * HEIGHT);
    vector<PlaceRec> places;
    int roadCount = 0;
    int buildingCount = 0;

    for(int y = 0; y < HEIGHT; y++){

        for(int x = 0; x < WIDTH; x++){

            int index = y * WIDTH + x;
            cells[index].zoneId = getZoneId(x, y);
            cells[index].streetId = getStreetId(x, y);

            if(isRoad(x, y)){
                cells[index].terrain = 1;
                roadCount++;
            }
            else{
                cells[index].terrain = 0;
                buildingCount++;
            }
        }
    }
    places.push_back(makePlace(0, 0, 1, 0, 0, "AEGIS CITY"));

    string zoneNames[8] = {
    "Liberty Zone",
    "Ghalib Zone",
    "Main Market Zone",
    "Commercial Zone",
    "Residential Zone",
    "Garden Zone",
    "Education Zone",
    "Community Zone"
    };

    for(int i = 0; i < 8; i++){

        int id = i + 1;

        int x = (i % 4) * 5 + 2;
        int y = (i / 4) * 10 + 5;
        places.push_back(makePlace(id, 0, 2, x, y, zoneNames[i]));
    }

    string streetNames[8][3] = {
    {"Liberty Road", "Market Lane", "Liberty Avenue"},
    {"Ghalib Road", "Ghalib Lane", "Central Avenue"},
    {"Main Market Road", "Shopping Lane", "Market Avenue"},
    {"Commercial Road", "Business Lane", "Trade Avenue"},
    {"Residential Road", "Rose Lane", "Jasmine Avenue"},
    {"Garden Road", "Park Lane", "Green Avenue"},
    {"Education Road", "School Lane", "College Avenue"},
    {"Community Road", "Mosque Lane", "Service Avenue"}
    };

    for(int i = 0; i < 8; i++){

        int zoneId = i + 1;
        int base = 9 + i * 3;

        int startX = (i % 4) * 5;
        int startY = (i / 4) * 10;

        // Vertical street
        places.push_back(makePlace(base, zoneId, 3,
        startX + 2, startY + 5, streetNames[i][0]));

        // First horizontal street
        places.push_back(makePlace(base + 1, zoneId, 3,
        startX + 1, startY + 2, streetNames[i][1]));

        // Second horizontal street
        places.push_back(makePlace(base + 2, zoneId, 3,
        startX + 1, startY + 7, streetNames[i][2]));
    }

    if(!addLandmark(cells, places, 33, 2, 3, "Liberty Market") ||
    !addLandmark(cells, places, 34, 7, 3, "Ghalib Market") ||
   !addLandmark(cells, places, 35, 12, 4, "Gulberg Hospital") ||
   !addLandmark(cells, places, 36, 17, 4, "Shopping Centre") ||
   !addLandmark(cells, places, 37, 3, 12, "City Pharmacy") ||
   !addLandmark(cells, places, 38, 7, 14, "Family Park") ||
   !addLandmark(cells, places, 39, 12, 14, "Community School") ||
   !addLandmark(cells, places, 40, 17, 14, "Central Mosque") ||
   !addLandmark(cells, places, 41, 4, 7, "Police Station") ||
   !addLandmark(cells, places, 42, 14, 7, "Corner Cafe") ||
   !addLandmark(cells, places, 43, 9, 17, "Bus Stop") ||
   !addLandmark(cells, places, 44, 14, 17, "Community Library")){

        cerr << "Failed to add landmark!" << endl;
        return 1;
    }
    int landmarkCount = 0;

    for(const MapCell& cell : cells){
        if(cell.terrain == 2){
            landmarkCount++;
        }
    }

    roadCount = roadCount - landmarkCount;
    cout << "Landmark cells: " << landmarkCount << endl;
    cout << "Road cells: " << roadCount << endl;
    cout << "Building cells: " << buildingCount << endl;

    cout << "AEGIS City Generator" << endl;
    cout << "Total cells: " << cells.size() << endl;

    cout << "Total places: " << places.size() << endl;

    for(const PlaceRec& place : places){
        cout << "ID: " << place.id  << " | Parent: " << place.parentId  << " | Kind: " << (int)place.kind   << " | Name: " << place.name << " | Location: (" << (int)place.x    << ", " << (int)place.y << ")"  << endl;
    }

    filesystem::create_directories("data");

    if(filesystem::exists("data/map.bin") || filesystem::exists("data/places.bin")){
        cerr << "City files already exist!" << endl;
        cerr << "Generation stopped to protect existing data." << endl;
        return 1;
    }

    //Generate map.bin
    string err;
    FixedFile<MapCell> mapFile;
    uint32_t extra = WIDTH * 65536 + HEIGHT;
    if(!mapFile.open("data/map.bin", err, extra)){
        cerr << "Failed to open map.bin: " << err << endl;
        return 1;
    }

    for(const MapCell& cell : cells){
        if(!mapFile.append(cell)){
            cerr << "Failed to write map cell!" << endl;
            return 1;
        }
    }

    cout << "map.bin generated successfully!" << endl;
    cout << "Map records: " << mapFile.count() << endl;

    // Generate places.bin
    FixedFile<PlaceRec> placesFile;
    if(!placesFile.open("data/places.bin", err)){
        cerr << "Failed to open places.bin: " << err << endl;
        return 1;
    }

    for(const PlaceRec& place : places){
        if(!placesFile.append(place)){
            cerr << "Failed to write place record!" << endl;
            return 1;
        }
    }

    cout << "places.bin generated successfully!" << endl;
    cout << "Place records: " << placesFile.count() << endl;

    return 0;

}