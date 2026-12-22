#pragma once
#include <cstdint>
#include <limits>
#include "server/auth/users.h"
#include "server/common/records.h"
#include "server/common/event_types.h"
#include "server/hazard/hazard_store.h"
#include "server/hazard/hazard_rules.h"

//save updated report quota inside event
inline bool saveReportQuotaPayload(EventRec& event, const UserRec& user){
    if(event.evType != EV_REPORT || event.actorId != user.id){
        return false;
    }

    if(user.windowCount == 0 || user.windowCount > std::numeric_limits<int32_t>::max() || user.windowStart < 0){
        return false;
    }

    uint64_t start = static_cast<uint64_t>(user.windowStart);
    event.valueA = static_cast<int32_t>(user.windowCount);

    //store complete window timestamp in two parts
    event.reserved2 = static_cast<uint32_t>(start >> 32);
    uint32_t low = static_cast<uint32_t>(start);

    if(low <= static_cast<uint32_t>(std::numeric_limits<int32_t>::max())){
        event.valueC = static_cast<int32_t>(low);
    }
    else{
        event.valueC = static_cast<int32_t>(static_cast<int64_t>(low) - 4294967296LL);
    }
    return true;
}

//recover report quota without counting the same event twice
inline bool redoReportQuota(UserStore& users, const EventRec& event){
    if(event.evType != EV_REPORT || event.seq == 0){
        return false;
    }

    //older report events have no quota payload
    if(event.valueA == 0){
        return true;
    }

    if(event.valueA < 0){
        return false;
    }

    UserRec user{};

    if(!users.get(event.actorId, user)){
        return false;
    }

    if(user.id != event.actorId){
        return false;
    }

    if(event.seq <= user.lastSeq){
        return true;
    }

    uint64_t start = (static_cast<uint64_t>(event.reserved2) << 32) | static_cast<uint32_t>(event.valueC);

    if(start > static_cast<uint64_t>(std::numeric_limits<int64_t>::max())){
        return false;
    }

    user.windowStart = static_cast<int64_t>(start);
    user.windowCount = static_cast<uint32_t>(event.valueA);
    user.lastSeq = event.seq;
    return users.update(user);
}

//calculate updated reputation of original reporter
inline bool saveConfirmReputationPayload(EventRec& event, const HazardRec& hazard, const UserRec& reporter, const ConfigRec& config){

    if(event.evType != EV_CONFIRM || event.targetId != hazard.id || reporter.id != hazard.reporterId || event.actorId == reporter.id){
        return false;
    }

    int threshold = config.slot[CFG_MIN_CONFIRMS];

    if(threshold <= 0 || event.valueA != hazard.confirms + 1){
        return false;
    }

    int points = 1;

    //give trust bonus only once
    bool bonus = (hazard.flags & 1) == 0 && hazard.confirms < threshold && event.valueA >= threshold;

    if(bonus){
        points += 2;
    }

    //prevent reputation overflow
    if(reporter.reputation >
       std::numeric_limits<int32_t>::max() - points){
        return false;
    }

    event.valueC = reporter.reputation + points;
    if (bonus) {
        event.reserved1[0] = 3;
    } else {
        event.reserved1[0] = 1;
    }

    return true;
}

//recover reporter reputation without adding points twice
inline bool redoConfirmReputation(
    UserStore& users,
    HazardStore& hazards,
    const EventRec& event){

    if(event.evType != EV_CONFIRM || event.seq == 0){
        return false;
    }

    //older events without reputation payload
    if((event.reserved1[0] & 1) == 0){
        return true;
    }

    HazardRec hazard{};

    if(!hazards.get(event.targetId, hazard)){
        return false;
    }

    UserRec reporter{};

    if(!users.get(hazard.reporterId, reporter)){
        return false;
    }

    //skip already applied events
    if(event.seq <= reporter.lastSeq){
        return true;
    }

    reporter.reputation = event.valueC;
    reporter.lastSeq = event.seq;

    return users.update(reporter);
}