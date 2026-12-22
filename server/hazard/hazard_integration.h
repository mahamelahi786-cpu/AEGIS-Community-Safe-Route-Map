#pragma once
#include <vector>
#include <string>
#include "server/admin/settings.h"
#include "server/hazard/hazard_store.h"
#include "server/hazard/hazard_events.h"
#include "server/storage/redo_registry.h"

//convert shared settings into hazard configuration
inline ConfigRec makeHazardConfig(const Settings& settings){
    ConfigRec config{

    };

    for(int i = 0; i < 16; i++){
        config.slot[i] = settings.v[i];
    }

    return config;
}

//collect all currently active hazards
inline bool collectActiveHazards(HazardStore& store, std::vector<HazardRec>& active, std::string& err){
    std::vector<HazardRec> result;
    for(uint32_t i = 0; i < store.count(); i++){
        HazardRec hazard{};
        if(!store.get(i + 1, hazard)){
            err = "Failed to read hazard record";
            return false;
        }

        if(isActiveHazard(hazard)){
            result.push_back(hazard);
        }
    }
    active.swap(result);
    err.clear();
    return true;
}

//reapply a hazard event during recovery
inline bool redoHazardEvent(HazardStore& store, const EventRec& event){
    if(event.seq == 0 || event.targetId == 0){
        return false;
    }
    HazardRec hazard{

    };
    if(event.targetId <= store.count()){
        if(!store.get(event.targetId, hazard)){
            return false;
        }

        //event already applied
        if(event.seq <= hazard.lastSeq){
            return true;
        }

        if(event.evType == EV_REPORT){
            return false;
        }

        if(!applyHazardEvent(event, hazard)){
            return false;
        }
        return store.update(hazard);
    }

    //recover a report missing from hazards.bin
    if(event.evType != EV_REPORT || event.targetId != store.nextId()){
        return false;
    }

    if(!applyHazardEvent(event, hazard)){
        return false;
    }

    return store.append(hazard);
}

//register all hazard events for startup recovery
inline void registerHazardRedo(RedoRegistry& redo, HazardStore& store){
    const uint8_t eventTypes[] = {
        EV_REPORT,
        EV_CONFIRM,
        EV_FIXED_VOTE,
        EV_EXPIRED,
        EV_UNDO,
        EV_REMOVED,
        EV_RESTORE
    };

    for(uint8_t type : eventTypes){
        redo.set(type, [&store](const EventRec& event){
            return redoHazardEvent(store, event);
        });
    }
}