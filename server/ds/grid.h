#pragma once
#include <vector>
#include <string>
#include <filesystem>
#include <cstdint>
#include "server/common/records.h"
#include "server/storage/fixed_file.h"
#include <utility>

struct CellOverlay{
    uint32_t activeByType[8] = {};
    int risk = 0;
};

class Grid{
private:
    int width = 0;
    int height = 0;
    std::vector<MapCell> cells;
    std::vector<CellOverlay> overlays;

    int index(int x, int y) const{
        return y * width + x;
    }

public:

    Grid(){

    }

    int getWidth() const{
        return width;
    }

    int getHeight() const{
        return height;
    }

    int size() const{
        return cells.size();
    }

    bool empty() const{
        return cells.empty();
    }

    bool inBounds(int x, int y) const{
        return x >= 0 && x < width && y >= 0 && y < height;
    }

    bool load(const std::string& path, std::string& err){
        // check if file exists
        if(!std::filesystem::exists(path)){
            err = "Map file does not exist";
            return false;
        }
        FixedFile<MapCell> file;

        if(!file.open(path, err)){
            return false;
        }

        // extract dimensions from header
        uint32_t extra = file.extra();
        int newWidth = extra / 65536;
        int newHeight = extra % 65536;

        // validate dimensions
        if(newWidth <= 0 || newHeight <= 0 ||
            newWidth > 256 || newHeight > 256){
            err = "Invalid map dimensions";
            return false;
        }
        // validate record count
        if(static_cast<uint64_t>(newWidth) * newHeight != file.count()){
            err = "Map record count does not match dimensions";
            return false;
        }

        // temporary vector bna rha ha
        std::vector<MapCell> newCells;

        for(uint32_t i = 0; i < file.count(); i++){
            MapCell cell{};

            if(!file.read(i, cell)){
                err = "Failed to read map cell";
                return false;
            }
            if(cell.terrain > 2){
                err = "Invalid terrain value";
                return false;
            }

            newCells.push_back(cell);
        }

        // update Grid after successful loading
        std::vector<CellOverlay> newOverlays(newCells.size());
        width = newWidth;
        height = newHeight;
        cells.swap(newCells);
        overlays.swap(newOverlays);
        err.clear();
        return true;
    }

    const MapCell* getCell(int x, int y) const{
        if(!inBounds(x, y)){
            return nullptr;
        }
        return &cells[index(x, y)];
    }

    bool isTraversable(int x, int y) const{
        const MapCell* cell = getCell(x, y);
        if(cell == nullptr){
            return false;
        }
        return cell->terrain == 1 || cell->terrain == 2;
    }

    int getZoneId(int x, int y) const{
        const MapCell* cell = getCell(x, y);
        if(cell == nullptr){
            return -1;
        }
        return cell->zoneId;
    }

    int getStreetId(int x, int y) const{

        const MapCell* cell = getCell(x, y);
        if(cell == nullptr){
            return -1;
        }
        return cell->streetId;
    }

    std::vector<std::pair<int, int>> getNeighbours(int x, int y) const{
        std::vector<std::pair<int, int>> neighbours;
        if(!isTraversable(x, y)){
            return neighbours;
        }
        int dx[] = {0, 0, -1, 1};
        int dy[] = {-1, 1, 0, 0};
        for(int i = 0; i < 4; i++){

            int nx = x + dx[i];
            int ny = y + dy[i];

            if(isTraversable(nx, ny)){
                neighbours.push_back({nx, ny});
            }
        }
        return neighbours;
    }

    uint32_t getActiveHazard(int x, int y, int type) const{
        if(!isTraversable(x, y) || type < 1 || type > 8){
            return 0;
        }
        return overlays[index(x, y)].activeByType[type - 1];
    }

    bool addHazard(int x, int y, int type, uint32_t hazardId){
        if(!isTraversable(x, y) || type < 1 || type > 8 || hazardId == 0){
            return false;
        }
        int i = index(x, y);
        if(overlays[i].activeByType[type - 1] != 0){
            return false;
        }

        overlays[i].activeByType[type - 1] = hazardId;
        return true;
    }

    bool removeHazard(int x, int y, int type, uint32_t hazardId){
        if(!isTraversable(x, y) || type < 1 || type > 8 || hazardId == 0){
            return false;
        }
        int i = index(x, y);

        if(overlays[i].activeByType[type - 1] != hazardId){
            return false;
        }

        overlays[i].activeByType[type - 1] = 0;
        return true;
    }

    int getRisk(int x, int y) const{
        if(!inBounds(x, y)){
            return -1;
        }
        return overlays[index(x, y)].risk;
    }

    bool setRisk(int x, int y, int risk){
        if(!isTraversable(x, y) || risk < 0){
            return false;
        }
        overlays[index(x, y)].risk = risk;

        return true;
    }
};