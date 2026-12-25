#pragma once
#include <cstdint>
#include <string>
#include <algorithm>
#include <limits>
#include "server/hazard/hazard_events.h"
#include "server/hazard/hazard_store.h"
#include "server/hazard/risk.h"
#include "server/hazard/map_version.h"
#include "server/storage/event_log.h"
#include "server/hazard/hazard_history.h"

inline bool validateHazardReport(
    const Grid& grid,
    const ConfigRec& config,
    uint32_t userId,
    int x,
    int y,
    int type,
    int severity,
    std::string& err){

    if(userId == 0){
        err = "Invalid user";
        return false;
    }

    if(!grid.inBounds(x, y)){
        err = "Invalid map coordinates";
        return false;
    }

    if(!grid.isTraversable(x, y)){
        err = "Hazards can only be reported on roads and landmarks";
        return false;
    }

    if(!isValidHazardType(type)){
        err = "Invalid hazard type";
        return false;
    }

    if(!isValidSeverity(severity, config) || severity > std::numeric_limits<uint8_t>::max()){
        err = "Invalid hazard severity";
        return false;
    }

    err.clear();
    return true;
}


inline uint32_t findDuplicateHazard(
    const Grid& grid,
    int x,
    int y,
    int type){

    if(!grid.isTraversable(x, y) || !isValidHazardType(type)){
        return 0;
    }

    return grid.getActiveHazard(x, y, type);
}

//check whether user has already voted on this hazard
inline bool checkPreviousVote(EventLog& log, uint32_t hazardId, uint32_t userId, int eventType, bool& alreadyVoted, HazardHistory* history = nullptr){
    alreadyVoted = false;
    HazardHistory temporaryHistory;
    if(history == nullptr){
        history = &temporaryHistory;
    }
    std::string err;
    if(!history->sync(log, err)){
        return false;
    }
    alreadyVoted = history->hasVoted(hazardId, userId, eventType);
    return true;
}

//prepare event for a new hazard
inline bool prepareReportEvent(const Grid& grid, HazardStore& store, EventLog& log, const ConfigRec& config, uint32_t userId, int x, int y, int type, int severity, int64_t now, EventRec& event, std::string& err){
    if(!validateHazardReport(grid, config, userId, x, y, type, severity, err)){
        return false;
    }
    if(findDuplicateHazard(grid, x, y, type) != 0){
        err = "Hazard already exists";
        return false;
    }
    uint32_t id = store.nextId();
    if(id == 0){
        err = "Hazard ID limit reached";
        return false;
    }
    if(config.slot[CFG_EXPIRY_HOURS] <= 0){
        err = "Invalid expiry configuration";
        return false;
    }
    int64_t eventTime = std::max(now, log.lastTime());
    event = EventRec{

    };
    event.evType = EV_REPORT;
    event.actorId = userId;
    event.targetId = id;
    event.x = static_cast<uint8_t>(x);
    event.y = static_cast<uint8_t>(y);
    event.hazType = static_cast<uint8_t>(type);
    event.severity = static_cast<uint8_t>(severity);
    event.time = eventTime;
    event.valueB = calculateExpiry(eventTime, config);
    err.clear();
    return true;
}

// save new hazard report
inline bool saveReportEvent(EventRec& event, EventLog& log, HazardStore& store, Grid& grid, const ConfigRec& config, MapVersion& mapVersion, std::string& err){
    if(event.evType != EV_REPORT || event.targetId != store.nextId()){
        err = "Invalid report event";
        return false;
    }
    if(!validateHazardReport(grid, config, event.actorId, event.x, event.y, event.hazType, event.severity, err)){
        return false;
    }
    if(findDuplicateHazard(
        grid, event.x, event.y, event.hazType) != 0){
        err = "Hazard already exists";
        return false;
    }
    if(config.slot[CFG_EXPIRY_HOURS] <= 0){
        err = "Invalid expiry configuration";
        return false;
    }
    if(log.lastSeq() == std::numeric_limits<uint32_t>::max()){
        err = "Event sequence limit reached";
        return false;
    }
    event.time = std::max(event.time, log.lastTime());
    event.valueB = calculateExpiry(event.time, config);
    event.seq = log.lastSeq() + 1;
    HazardRec hazard{

    };
    if(!applyHazardEvent(event, hazard)){
        err = "Cannot apply report event";
        return false;
    }
    // save event first
    if(log.append(event, event.time) == 0){
        err = "Event log write failed; recovery required";
        return false;
    }
    // save hazard record
    if(!store.append(hazard)){
        err = "Hazard storage failed; recovery required";
        return false;
    }
    // update grid
    if(!grid.addHazard(hazard.x, hazard.y, hazard.type, hazard.id)){
        err = "Grid update failed; recovery required";
        return false;
    }
    // calculate updated cell risk
    bool night = isNightTime(event.time, config);
    int risk = 0;
    if(!calculateCellRisk(
        grid, store, config,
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

inline bool prepareConfirmEvent(HazardStore& store,EventLog& log,const ConfigRec& config,uint32_t hazardId,uint32_t userId,int64_t now,EventRec& event,std::string& err, HazardHistory* history = nullptr){
    if(userId == 0){
        err = "Invalid user";
        return false;
    }
    HazardRec hazard{

    };
    if(!store.get(hazardId, hazard)){
        err = "Hazard not found";
        return false;
    }
    int64_t eventTime = std::max(now, log.lastTime());
    if(!isActiveHazard(hazard) || shouldExpire(hazard, eventTime)){
        err = "Hazard is no longer active";
        return false;
    }
    if(hazard.reporterId == userId){
        err = "Cannot confirm your own hazard";
        return false;
    }
    bool alreadyVoted = false;
    if(!checkPreviousVote(log, hazardId, userId, EV_CONFIRM, alreadyVoted, history)){
        err = "Cannot read event history";
        return false;
    }
    if(alreadyVoted){
        err = "You have already confirmed this hazard";
        return false;
    }
    if(hazard.confirms == std::numeric_limits<uint16_t>::max()){
        err = "Confirmation limit reached";
        return false;
    }
    if(config.slot[CFG_EXPIRY_HOURS] <= 0){
        err = "Invalid expiry configuration";
        return false;
    }
    event = EventRec{

    };
    event.evType = EV_CONFIRM;
    event.actorId = userId;
    event.targetId = hazardId;
    event.x = hazard.x;
    event.y = hazard.y;
    event.hazType = hazard.type;
    event.severity = hazard.severity;
    event.time = eventTime;
    event.valueA = hazard.confirms + 1;
    event.valueB = std::max(hazard.expiresAt, calculateExpiry(eventTime, config));
    err.clear();
    return true;
}

// prepare fixed confirmation
inline bool prepareFixedVoteEvent(HazardStore& store, EventLog& log, const ConfigRec& config, uint32_t hazardId, uint32_t userId, int64_t now, EventRec& event, std::string& err, HazardHistory* history = nullptr){
    if(userId == 0){
        err = "Invalid user";
        return false;
    }
    HazardRec hazard{

    };
    if(!store.get(hazardId, hazard)){
        err = "Hazard not found";
        return false;
    }
    int64_t eventTime = std::max(now, log.lastTime());
    if(!isActiveHazard(hazard) || shouldExpire(hazard, eventTime)){
        err = "Hazard is no longer active";
        return false;
    }
    bool alreadyVoted = false;

    if(!checkPreviousVote(log, hazardId, userId, EV_FIXED_VOTE, alreadyVoted, history)){
        err = "Cannot read event history";
        return false;
    }
    if(alreadyVoted){
        err = "You have already voted Fixed";
        return false;
    }
    if(hazard.fixedVotes == std::numeric_limits<uint16_t>::max()){
        err = "Fixed vote limit reached";
        return false;
    }
    if(config.slot[CFG_MIN_CONFIRMS] <= 0){
        err = "Invalid confirmation configuration";
        return false;
    }
    event = EventRec{

    };
    event.evType = EV_FIXED_VOTE;
    event.actorId = userId;
    event.targetId = hazardId;
    event.x = hazard.x;
    event.y = hazard.y;
    event.hazType = hazard.type;
    event.severity = hazard.severity;
    event.time = eventTime;
    event.valueA = hazard.fixedVotes + 1;
    if(event.valueA >= config.slot[CFG_MIN_CONFIRMS]){
        event.valueC = 1;
    }
    else{
        event.valueC = 0;
    }
    err.clear();
    return true;
}

// save Still there or fixed vote
inline bool saveVoteEvent(EventRec& event, EventLog& log, HazardStore& store, Grid& grid, const ConfigRec& config, MapVersion& mapVersion, std::string& err, HazardHistory* history = nullptr){
    if(event.evType != EV_CONFIRM && event.evType != EV_FIXED_VOTE){
        err = "Invalid vote event";
        return false;
    }
    if(log.lastSeq() == std::numeric_limits<uint32_t>::max()){
        err = "Event sequence limit reached";
        return false;
    }
    EventRec prepared{

    };

    // validate again before saving
    if(event.evType == EV_CONFIRM){
        if(!prepareConfirmEvent(store, log, config, event.targetId, event.actorId, event.time, prepared, err, history)){
            return false;
        }
        // preserve reputation payload supplied by user service
        prepared.valueC = event.valueC;
        prepared.reserved1[0] = event.reserved1[0];
    }
    else{
        if(!prepareFixedVoteEvent(store, log, config, event.targetId, event.actorId, event.time, prepared, err, history)){
            return false;
        }
    }
    event = prepared;
    HazardRec hazard{

    };
    if(!store.get(event.targetId, hazard)){
        err = "Hazard not found";
        return false;
    }
    // verify active grid reference
    if(grid.getActiveHazard(hazard.x, hazard.y, hazard.type) != hazard.id){
        err = "Invalid Grid hazard reference";
        return false;
    }

    event.seq = log.lastSeq() + 1;
    // apply changes to local record
    if(!applyHazardEvent(event, hazard)){
        err = "Cannot apply vote event";
        return false;
    }
    // save event first
    if(log.append(event, event.time) == 0){
        err = "Event log write failed; recovery required";
        return false;
    }
    // update binary hazard record
    if(!store.update(hazard)){
        err = "Hazard update failed; recovery required";
        return false;
    }
    // remove resolved hazard from active Grid
    if(!isActiveHazard(hazard)){
        if(!grid.removeHazard(hazard.x, hazard.y, hazard.type, hazard.id)){
            err = "Grid removal failed; recovery required";
            return false;
        }
    }
    // recalculate affected cell risk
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