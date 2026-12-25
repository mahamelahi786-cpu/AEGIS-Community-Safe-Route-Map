#pragma once
#include <string>
#include <vector>
#include "server/hazard/hazard_integration.h"
#include "server/hazard/risk.h"
#include "server/hazard/map_version.h"
#include "server/hazard/expiry_manager.h"
#include "server/ds/bloom.h"
#include "server/places/place_store.h"
#include "server/hazard/lifecycle_service.h"
#include "server/hazard/hazard_history.h"

class HazardRuntime{
public:
    HazardStore store;
    Grid grid;
    PlaceStore places;
    AreaTree areaTree;
    BST placeBST;
    CountingBloom bloom;
    ExpiryManager expiryManager;
    UndoManager undoManager;
    RecycleManager recycleManager;
    HazardHistory history;
    MapVersion mapVersion;
    bool night = false;


    explicit HazardRuntime(int64_t now) : mapVersion(now){

    }

    //open required binary files
    bool open(const std::string& dataDir, std::string& err){
        if(!grid.load(dataDir + "/map.bin", err)){
            return false;
        }

        if(!places.load(dataDir + "/places.bin", err)){
            return false;
        }

        //build area tree and search BST
        if(!places.buildAreaTree(areaTree, err)){
            return false;
        }

        if(!places.buildBST(placeBST, err)){
            return false;
        }

        if(!places.validateGrid(grid, err)){
            return false;
        }

        if(!store.open(dataDir + "/hazards.bin", err)){
            return false;
        }

        err.clear();
        return true;
    }

    //rebuild bloom from currently active hazards
    bool rebuildBloom(std::string& err){
        std::vector<HazardRec> active;
        if(!collectActiveHazards(store, active, err)){
            return false;
        }
        bloom.clear();

        for(const HazardRec& hazard : active){
            bloom.add(hazardKey(hazard.x, hazard.y, hazard.type));
        }
        return true;
    }

    //rebuild runtime data after event recovery
    bool rebuild(const Settings& settings, int64_t now, std::string& err, EventLog* log = nullptr){
        ConfigRec config = makeHazardConfig(settings);

        if(!store.rebuildGrid(grid, err)){
            return false;
        }

        if(!rebuildBloom(err)){
            return false;
        }

        if(!expiryManager.rebuild(store, err)){
            return false;
        }

        if(log != nullptr){
            if(!undoManager.rebuild(store, *log, err)){
                return false;
            }

            if(!history.rebuild(*log, err)){
                return false;
            }
        }
        else{
            history.clear();

            if(!undoManager.rebuild(store, err)){
                return false;
            }
        }

        if(!recycleManager.rebuild(store, err)){
            return false;
        }

        if(!recalculateGridRisk(grid, store, config, now, err)){
            return false;
        }

        night = isNightTime(now, config);

        err.clear();
        return true;
    }

    //recalculate risks after settings or day or night change
    bool refreshRisk(const Settings& settings, int64_t now, std::string& err){
        ConfigRec config = makeHazardConfig(settings);
        if(!recalculateGridRisk(grid, store, config, now, err)){
            return false;
        }
        night = isNightTime(now, config);
        mapVersion.increment();
        err.clear();
        return true;
    }

    //process automatic expiry and day or night changes
    bool tick(EventLog& log, const Settings& settings, int64_t now, int& expiredCount, std::string& err){
        ConfigRec config = makeHazardConfig(settings);
        if(!processExpiredHazards(expiryManager, store, log, grid, config, mapVersion, now, expiredCount, err)){
            return false;
        }

        //update bloom after hazard expiry
        if(expiredCount > 0){
            if(!rebuildBloom(err)){
                return false;
            }
        }
        //update all cell risks when day or night changes
        if(night != isNightTime(now, config)){
            if(!refreshRisk(settings, now, err)){
                return false;
            }
        }
        err.clear();
        return true;
    }

    //total hazards including historical records
    uint32_t totalHazards() const{
        return store.count();
    }

    //count currently active hazards
    bool activeHazardCount(uint32_t& count, std::string& err){
        std::vector<HazardRec> active;
        if(!collectActiveHazards(store, active, err)){
            return false;
        }

        count = static_cast<uint32_t>(active.size());
        return true;
    }
};