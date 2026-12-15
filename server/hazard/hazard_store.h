#pragma once
#include <cstdint>
#include <string>
#include <limits>
#include "server/common/records.h"
#include "server/storage/fixed_file.h"
#include "server/hazard/hazard_rules.h"
#include "server/ds/grid.h"

class HazardStore{
private:
    FixedFile<HazardRec> file;

    bool isValidRecord(const HazardRec& hazard) const{
        return hazard.id != 0 && hazard.reporterId != 0 && isValidHazardType(hazard.type) && isValidHazardStatus(hazard.status) && hazard.severity >= 1 && hazard.expiresAt >= hazard.createdAt;
    }
public:
    bool open(const std::string& path, std::string& err){
        return file.open(path, err);
    }

    uint32_t count() const{
        return file.count();
    }

    bool empty() const{
        return count() == 0;
    }

    uint32_t nextId() const{
        if(count() == std::numeric_limits<uint32_t>::max()){
            return 0;
        }

        return count() + 1;
    }

    bool get(uint32_t id, HazardRec& hazard){
        if(id == 0 || id > count()){
            return false;
        }
        if(!file.read(id - 1, hazard)){
            return false;
        }

        return hazard.id == id;
    }

    bool append(const HazardRec& hazard){
        if(!isValidRecord(hazard)){
            return false;
        }
        if(hazard.id != nextId()){
            return false;
        }
        return file.append(hazard);
    }

    bool update(const HazardRec& hazard){
        if(!isValidRecord(hazard)){
            return false;
        }
        HazardRec oldHazard{};

        if(!get(hazard.id, oldHazard)){
            return false;
        }
        if(hazard.reporterId != oldHazard.reporterId || hazard.x != oldHazard.x || hazard.y != oldHazard.y || hazard.type != oldHazard.type || hazard.severity != oldHazard.severity || hazard.createdAt != oldHazard.createdAt){
            return false;
        }

        if(hazard.lastSeq < oldHazard.lastSeq){
            return false;
        }
        return file.write(hazard.id - 1, hazard);
    }

    bool rebuildGrid(Grid& grid, std::string& err){
        if(grid.empty()){
            err = "Grid is not loaded";
            return false;
        }

        for(uint32_t i = 0; i < count(); i++){
            HazardRec hazard{};
            if(!get(i + 1, hazard) || !isValidRecord(hazard)){
                err = "Invalid hazard record: " + std::to_string(i + 1);
                return false;
            }

            if(!grid.isTraversable(hazard.x, hazard.y)){
                err = "Invalid hazard location: " + std::to_string(hazard.id);
                return false;
            }
        }

        Grid newGrid = grid;

        for(int y = 0; y < newGrid.getHeight(); y++){
            for(int x = 0; x < newGrid.getWidth(); x++){
                if(!newGrid.isTraversable(x, y)){
                    continue;
                }
                for(int type = POTHOLE; type <= ACCIDENT; type++){
                    uint32_t id = newGrid.getActiveHazard(x, y, type);
                    if(id != 0){
                        newGrid.removeHazard(x, y, type, id);
                    }
                }
                newGrid.setRisk(x, y, 0);
            }
        }

        for(uint32_t i = 0; i < count(); i++){
            HazardRec hazard{};
            if(!get(i + 1, hazard)){
                err = "Cannot read hazard record";
                return false;
            }

            if(!isActiveHazard(hazard)){
                continue;
            }

            if(!newGrid.addHazard(hazard.x, hazard.y, hazard.type, hazard.id)){
                err = "Cannot restore hazard: " + std::to_string(hazard.id);
                return false;
            }
        }
        grid = newGrid;
        err.clear();
        return true;
    }

};