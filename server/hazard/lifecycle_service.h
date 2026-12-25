#pragma once

#include <cstdint>
#include <string>
#include <algorithm>
#include <limits>
#include "server/hazard/hazard_service.h"
#include "server/hazard/expiry_manager.h"
#include "server/hazard/undo_manager.h"
#include "server/hazard/recycle_manager.h"

//prepare event for expiry, undo or admin removal
inline bool prepareResolveEvent(HazardStore& store, EventLog& log, uint32_t hazardId, uint32_t actorId, int eventType, int64_t now, EventRec& event, std::string& err){

    if(eventType != EV_EXPIRED && eventType != EV_UNDO && eventType != EV_REMOVED){
        err = "Invalid resolution event";
        return false;
    }

    HazardRec hazard{};

    if(!store.get(hazardId, hazard)){
        err = "Hazard not found";
        return false;
    }

    if(!isActiveHazard(hazard)){
        err = "Hazard is not active";
        return false;
    }

    int64_t eventTime = std::max(now, log.lastTime());

    if(eventTime < hazard.createdAt){
        err = "Invalid event time";
        return false;
    }

    if(eventType == EV_EXPIRED){
        if(!shouldExpire(hazard, eventTime)){
            err = "Hazard has not expired yet";
            return false;
        }
        actorId = 0;
    }
    else{
        if(actorId == 0){
            err = "Invalid user";
            return false;
        }
        if(shouldExpire(hazard, eventTime)){
            err = "Hazard has already expired";
            return false;
        }
        if(eventType == EV_UNDO && !canUndoHazard(hazard, actorId)){
            err = "Hazard cannot be undone";
            return false;
        }
    }

    event = EventRec{};
    event.evType = static_cast<uint8_t>(eventType);
    event.actorId = actorId;
    event.targetId = hazard.id;
    event.x = hazard.x;
    event.y = hazard.y;
    event.hazType = hazard.type;
    event.severity = hazard.severity;
    event.time = eventTime;

    err.clear();
    return true;
}

//save expiry, undo or removal event
inline bool saveResolveEvent(EventRec& event, EventLog& log, HazardStore& store, Grid& grid, const ConfigRec& config, MapVersion& mapVersion, std::string& err){
    if(log.lastSeq() == std::numeric_limits<uint32_t>::max()){
        err = "Event sequence limit reached";
        return false;
    }
    EventRec prepared{};
    if(!prepareResolveEvent(store, log, event.targetId,
        event.actorId, event.evType, event.time, prepared, err)){
        return false;
    }

    event = prepared;
    HazardRec hazard{};

    if(!store.get(event.targetId, hazard)){
        err = "Hazard not found";
        return false;
    }

    //check active hazard in grid
    if(grid.getActiveHazard(hazard.x, hazard.y, hazard.type) != hazard.id){
        err = "Invalid Grid hazard reference";
        return false;
    }

    event.seq = log.lastSeq() + 1;

    //apply changes to local hazard record
    if(!applyHazardEvent(event, hazard)){
        err = "Cannot apply resolution event";
        return false;
    }

    //save event first
    if(log.append(event, event.time) == 0){
        err = "Event log write failed; recovery required";
        return false;
    }

    //update binary hazard record
    if(!store.update(hazard)){
        err = "Hazard update failed; recovery required";
        return false;
    }

    //remove hazard from active grid
    if(!grid.removeHazard(hazard.x, hazard.y, hazard.type, hazard.id)){
        err = "Grid removal failed; recovery required";
        return false;
    }

    //recalculate affected cell risk
    bool night = isNightTime(event.time, config);
    int risk = 0;

    if(!calculateCellRisk(grid, store, config, hazard.x, hazard.y, night, risk)){
        err = "Risk calculation failed; recovery required";
        return false;
    }

    if(!grid.setRisk(hazard.x, hazard.y, risk)){
        err = "Risk update failed; recovery required";
        return false;
    }

    mapVersion.increment();
    err.clear();
    return true;
}

//process all hazards whose expiry time has arrived
inline bool processExpiredHazards(ExpiryManager& expiryManager, HazardStore& store, EventLog& log, Grid& grid, const ConfigRec& config, MapVersion& mapVersion, int64_t now, int& expiredCount, std::string& err){
    expiredCount = 0;
    err.clear();

    int64_t eventTime = std::max(now, log.lastTime());
    while(true){
        HazardRec hazard{};
        if(!expiryManager.getNextDue(store, eventTime, hazard, err)){
            if(!err.empty()){
                return false;
            }
            break;
        }

        EventRec event{};
        if(!prepareResolveEvent(store, log, hazard.id, 0, EV_EXPIRED, eventTime, event, err)){
            return false;
        }

        if(!saveResolveEvent(event, log, store, grid, config, mapVersion, err)){
            return false;
        }

        //remove heap entry after successful expiry
        if(!expiryManager.removeProcessed(hazard)){
            err = "Expiry heap update failed; recovery required";
            return false;
        }

        expiredCount++;
    }

    err.clear();
    return true;
}

// undo the latest eligible report of a user
inline bool processUndo(UndoManager& undoManager, RecycleManager& recycleManager, HazardStore& store, EventLog& log, Grid& grid, const ConfigRec& config, MapVersion& mapVersion, uint32_t userId, int64_t now, std::string& err){
    err.clear();
    if(userId == 0){
        err = "Invalid user";
        return false;
    }
    int64_t eventTime = std::max(now, log.lastTime());
    HazardRec hazard{};

    //find latest eligible hazard from user's stack
    if(!undoManager.getNextUndo(store, userId, eventTime, hazard, err)){
        if(err.empty()){
            err = "No eligible hazard to undo";
        }

        return false;
    }

    EventRec event{};

    if(!prepareResolveEvent(store, log, hazard.id, userId, EV_UNDO, eventTime, event, err)){
        return false;
    }

    if(!saveResolveEvent(event, log, store, grid, config, mapVersion, err)){
        return false;
    }

    //remove successfully undone hazard from undo stack
    if(!undoManager.removeProcessed(userId, hazard.id)){
        err = "Undo stack update failed; recovery required";
        return false;
    }

    //read updated hazard record
    if(!store.get(hazard.id, hazard)){
        err = "Cannot read undone hazard; recovery required";
        return false;
    }

    //add undone hazard to recycle stack
    if(!recycleManager.recordRemoval(hazard)){
        err = "Recycle stack update failed; recovery required";
        return false;
    }
    err.clear();
    return true;
}

//remove a specific hazard by an authorized admin
inline bool processAdminRemoval(RecycleManager& recycleManager, HazardStore& store, EventLog& log, Grid& grid, const ConfigRec& config, MapVersion& mapVersion, uint32_t adminId, bool isAdmin, uint32_t hazardId, int64_t now, std::string& err){
    err.clear();

    if(adminId == 0 || !isAdmin){
        err = "Admin access required";
        return false;
    }

    EventRec event{};

    if(!prepareResolveEvent(store, log, hazardId, adminId, EV_REMOVED, now, event, err)){
        return false;
    }

    if(!saveResolveEvent(event, log, store, grid, config, mapVersion, err)){
        return false;
    }

    HazardRec hazard{};

    //read updated hazard record
    if(!store.get(hazardId, hazard)){
        err = "Cannot read removed hazard; recovery required";
        return false;
    }

    //add removed hazard to recycle stack
    if(!recycleManager.recordRemoval(hazard)){
        err = "Recycle stack update failed; recovery required";
        return false;
    }

    err.clear();
    return true;
}

// prepare event to restore a removed or undone hazard
inline bool prepareRestoreEvent(HazardStore& store, EventLog& log, const Grid& grid, const ConfigRec& config, uint32_t hazardId, uint32_t adminId, int64_t now, EventRec& event, std::string& err){
    if(adminId == 0){
        err = "Invalid admin";
        return false;
    }

    HazardRec hazard{};

    if(!store.get(hazardId, hazard)){
        err = "Hazard not found";
        return false;
    }

    if(hazard.status != HAZARD_REMOVED && hazard.status != HAZARD_UNDONE){
        err = "Hazard cannot be restored";
        return false;
    }

    if(!grid.isTraversable(hazard.x, hazard.y)){
        err = "Invalid hazard location";
        return false;
    }

    //prevent duplicate active hazards
    if(grid.getActiveHazard(hazard.x, hazard.y, hazard.type) != 0){
        err = "Same hazard type already active at this location";
        return false;
    }

    int64_t eventTime = std::max(now, log.lastTime());

    if(eventTime < hazard.resolvedAt){
        err = "Invalid restoration time";
        return false;
    }

    int64_t expiry = calculateExpiry(eventTime, config);

    if(expiry <= eventTime){
        err = "Invalid expiry time";
        return false;
    }

    event = EventRec{};

    event.evType = EV_RESTORE;
    event.actorId = adminId;
    event.targetId = hazard.id;
    event.x = hazard.x;
    event.y = hazard.y;
    event.hazType = hazard.type;
    event.severity = hazard.severity;
    event.time = eventTime;
    event.valueB = expiry;

    err.clear();
    return true;
}

// save restoration and update the active map
inline bool saveRestoreEvent(EventRec& event, EventLog& log, HazardStore& store, Grid& grid, const ConfigRec& config, MapVersion& mapVersion, std::string& err){
    if(event.evType != EV_RESTORE){
        err = "Invalid restoration event";
        return false;
    }

    if(log.lastSeq() == std::numeric_limits<uint32_t>::max()){
        err = "Event sequence limit reached";
        return false;
    }

    EventRec prepared{};

    if(!prepareRestoreEvent(store, log, grid, config,
        event.targetId, event.actorId, event.time, prepared, err)){
        return false;
    }

    event = prepared;

    HazardRec hazard{};

    if(!store.get(event.targetId, hazard)){
        err = "Hazard not found";
        return false;
    }

    event.seq = log.lastSeq() + 1;

    if(!applyHazardEvent(event, hazard)){
        err = "Cannot apply restoration event";
        return false;
    }

    //save event before updating binary record
    if(log.append(event, event.time) == 0){
        err = "Event log write failed; recovery required";
        return false;
    }

    if(!store.update(hazard)){
        err = "Hazard update failed; recovery required";
        return false;
    }

    //add restored hazard back to grid
    if(!grid.addHazard(hazard.x, hazard.y, hazard.type, hazard.id)){
        err = "Grid restoration failed; recovery required";
        return false;
    }

    bool night = isNightTime(event.time, config);
    int risk = 0;

    if(!calculateCellRisk(grid, store, config,
        hazard.x, hazard.y, night, risk)){
        err = "Risk calculation failed; recovery required";
        return false;
    }

    if(!grid.setRisk(hazard.x, hazard.y, risk)){
        err = "Risk update failed; recovery required";
        return false;
    }

    mapVersion.increment();
    err.clear();
    return true;
}

//restore the latest eligible hazard from recycle stack
inline bool processRestore(RecycleManager& recycleManager, UndoManager& undoManager, ExpiryManager& expiryManager, HazardStore& store, EventLog& log, Grid& grid, const ConfigRec& config, MapVersion& mapVersion, uint32_t adminId, bool isAdmin, int64_t now, std::string& err){
    err.clear();
    if(adminId == 0 || !isAdmin){
        err = "Admin access required";
        return false;
    }

    HazardRec hazard{};

    //get latest restorable hazard
    if(!recycleManager.getNextRestore(store, hazard, err)){
        if(err.empty()){
            err = "No hazard available to restore";
        }
        return false;
    }

    EventRec event{};

    if(!prepareRestoreEvent(store, log, grid, config,
        hazard.id, adminId, now, event, err)){
        return false;
    }

    if(!saveRestoreEvent(event, log, store, grid,
        config, mapVersion, err)){
        return false;
    }

    //remove successfully restored hazard from recycle stack
    if(!recycleManager.removeProcessed(hazard.id)){
        err = "Recycle stack update failed; recovery required";
        return false;
    }

    //read updated active hazard
    if(!store.get(hazard.id, hazard)){
        err = "Cannot read restored hazard; recovery required";
        return false;
    }

    //schedule its new expiry
    if(!expiryManager.schedule(hazard)){
        err = "Expiry scheduling failed; recovery required";
        return false;
    }

    //rebuild undo stacks to maintain correct ordering
    if(!undoManager.rebuild(store, log, err)){
        err = "Undo rebuild failed; recovery required: " + err;
        return false;
    }
    err.clear();
    return true;
}

//save new report and update its undo and expiry entries
inline bool saveReportWithManagers(EventRec& event, EventLog& log, HazardStore& store, Grid& grid, const ConfigRec& config, MapVersion& mapVersion, UndoManager& undoManager, ExpiryManager& expiryManager, std::string& err){
    if(!saveReportEvent(event, log, store, grid, config, mapVersion, err)){
        return false;
    }

    HazardRec hazard{};

    if(!store.get(event.targetId, hazard)){
        err = "Cannot read new hazard; recovery required";
        return false;
    }

    if(!undoManager.recordReport(hazard)){
        err = "Undo stack update failed; recovery required";
        return false;
    }

    if(!expiryManager.schedule(hazard)){
        err = "Expiry scheduling failed; recovery required";
        return false;
    }

    err.clear();
    return true;
}

//save vote and schedule updated expiry after confirmation
inline bool saveVoteWithManagers(EventRec& event, EventLog& log, HazardStore& store, Grid& grid, const ConfigRec& config, MapVersion& mapVersion, ExpiryManager& expiryManager, std::string& err, HazardHistory* history = nullptr){
    if(!saveVoteEvent(event, log, store, grid, config, mapVersion, err, history)){
        return false;
    }

    if(event.evType == EV_CONFIRM){
        HazardRec hazard{};

        if(!store.get(event.targetId, hazard)){
            err = "Cannot read confirmed hazard; recovery required";
            return false;
        }

        if(!expiryManager.schedule(hazard)){
            err = "Expiry scheduling failed; recovery required";
            return false;
        }
    }
    err.clear();
    return true;
}