#pragma once
#include <cstdint>
#include <limits>
#include "server/common/records.h"
#include "server/common/event_types.h"
#include "server/hazard/hazard_rules.h"

inline bool applyReportEvent(const EventRec& event, HazardRec& hazard){

    if(event.evType != EV_REPORT || event.seq == 0 || event.targetId == 0 || event.actorId == 0 || !isValidHazardType(event.hazType) || event.severity == 0 || event.valueB < event.time){
        return false;
    }

    hazard = HazardRec{

    };
    hazard.id = event.targetId;
    hazard.reporterId = event.actorId;

    hazard.x = event.x;
    hazard.y = event.y;

    hazard.type = event.hazType;
    hazard.severity = event.severity;

    hazard.createdAt = event.time;
    hazard.expiresAt = event.valueB;

    hazard.status = HAZARD_ACTIVE;
    hazard.lastSeq = event.seq;
    return true;
}

inline bool applyConfirmEvent(const EventRec& event, HazardRec& hazard){
    if(event.evType != EV_CONFIRM || event.seq == 0 || hazard.id == 0 || event.targetId != hazard.id){
        return false;
    }

    if(event.seq <= hazard.lastSeq){
        return true;
    }

    if(!isActiveHazard(hazard) || event.actorId == 0 || event.actorId == hazard.reporterId || event.valueA < 1 || event.valueA > std::numeric_limits<uint16_t>::max() || event.valueA != hazard.confirms + 1 || event.valueB < hazard.expiresAt || event.valueB < event.time){
        return false;
    }

    hazard.confirms = static_cast<uint16_t>(event.valueA);
    hazard.expiresAt = event.valueB;

    //remember if trust bonus has already been awarded
    if((event.reserved1[0] & 3) == 3){
        hazard.flags |= 1;
    }
    hazard.lastSeq = event.seq;
        return true;
    }

inline bool applyFixedVoteEvent(const EventRec& event, HazardRec& hazard){
    if(event.evType != EV_FIXED_VOTE || event.seq == 0 || hazard.id == 0 || event.targetId != hazard.id){
        return false;
    }

    if(event.seq <= hazard.lastSeq){
        return true;
    }

    if(!isActiveHazard(hazard) || event.actorId == 0 || event.valueA < 1 || event.valueA > std::numeric_limits<uint16_t>::max() || event.valueA != hazard.fixedVotes + 1 || (event.valueC != 0 && event.valueC != 1)){
        return false;
    }

    hazard.fixedVotes = static_cast<uint16_t>(event.valueA);

    if(event.valueC == 1){
        hazard.status = HAZARD_FIXED;
        hazard.resolvedAt = event.time;
    }
    hazard.lastSeq = event.seq;
    return true;
}

inline bool applyResolveEvent(const EventRec& event, HazardRec& hazard){
    if(event.evType != EV_EXPIRED && event.evType != EV_UNDO && event.evType != EV_REMOVED){
        return false;
    }

    if(event.seq == 0 || hazard.id == 0 || event.targetId != hazard.id){
        return false;
    }

    if(event.seq <= hazard.lastSeq){
        return true;
    }

    if(!isActiveHazard(hazard)){
        return false;
    }

    if(event.time < hazard.createdAt){
        return false;
    }

    if(event.evType == EV_EXPIRED){
        if(!shouldExpire(hazard, event.time)){
            return false;
        }
        hazard.status = HAZARD_EXPIRED;
    }
    else if(event.evType == EV_UNDO){
        if(!canUndoHazard(hazard, event.actorId)){
            return false;
        }
        hazard.status = HAZARD_UNDONE;
    }
    else{
        if(event.actorId == 0){
            return false;
        }
        hazard.status = HAZARD_REMOVED;
    }

    hazard.resolvedAt = event.time;
    hazard.lastSeq = event.seq;
    return true;
}

inline bool applyRestoreEvent(const EventRec& event, HazardRec& hazard){
    if(event.evType != EV_RESTORE || event.seq == 0 || event.actorId == 0 || hazard.id == 0 || event.targetId != hazard.id){
        return false;
    }
    if(event.seq <= hazard.lastSeq){
        return true;
    }
    if(hazard.status != HAZARD_REMOVED && hazard.status != HAZARD_UNDONE){
        return false;
    }
    if(event.valueB <= event.time || event.time < hazard.resolvedAt){
        return false;
    }
    hazard.status = HAZARD_ACTIVE;
    hazard.expiresAt = event.valueB;
    hazard.resolvedAt = 0;
    hazard.lastSeq = event.seq;
    return true;
}

inline bool applyHazardEvent(const EventRec& event, HazardRec& hazard){
    switch(event.evType){
        case EV_REPORT:
            if(hazard.id != 0){
                return hazard.id == event.targetId && event.seq != 0 && event.seq <= hazard.lastSeq;
            }
            return applyReportEvent(event, hazard);

        case EV_CONFIRM:
            return applyConfirmEvent(event, hazard);

        case EV_FIXED_VOTE:
            return applyFixedVoteEvent(event, hazard);

        case EV_EXPIRED:
        case EV_UNDO:
        case EV_REMOVED:
            return applyResolveEvent(event, hazard);

        case EV_RESTORE:
            return applyRestoreEvent(event, hazard);

        default:
            return false;
    }
}