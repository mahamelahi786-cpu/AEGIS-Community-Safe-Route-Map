#pragma once
#include <cstdint>
#include <string>
#include "server/common/records.h"

enum HazardType{

    POTHOLE = 1,
    OPEN_MANHOLE = 2,
    SNATCHING = 3,
    DARK_STREET = 4,
    FLOODING = 5,
    CONSTRUCTION = 6,
    ROAD_BLOCKAGE = 7,
    ACCIDENT = 8
};

enum HazardStatus{

    HAZARD_ACTIVE = 1,
    HAZARD_FIXED = 2,
    HAZARD_EXPIRED = 3,
    HAZARD_UNDONE = 4,
    HAZARD_REMOVED = 5
};

//validate hazard ki type
inline bool isValidHazardType(int type){
    return type >= POTHOLE && type <= ACCIDENT;
}

//validate usska status
inline bool isValidHazardStatus(int status){
    return status >= HAZARD_ACTIVE && status <= HAZARD_REMOVED;
}

//validate severity
inline bool isValidSeverity(int severity, const ConfigRec& config){
    return severity >= 1 && severity <= config.slot[CFG_MAX_SEVERITY];
}

//check active hazard
inline bool isActiveHazard(const HazardRec& hazard){
    return hazard.status == HAZARD_ACTIVE;
}

//hazard name
inline std::string getHazardName(int type){
    switch(type){
        case POTHOLE:
            return "Pothole";
        case OPEN_MANHOLE:
            return "Open manhole";
        case SNATCHING:
            return "Snatching hotspot";
        case DARK_STREET:
            return "Dark street";
        case FLOODING:
            return "Flooding";
        case CONSTRUCTION:
            return "Construction";
        case ROAD_BLOCKAGE:
            return "Road blockage";
        case ACCIDENT:
            return "Accident";
        default:
            return "Unknown hazard";
    }
}

//hazard code
inline std::string getHazardCode(int type){
    switch(type){
        case POTHOLE:
            return "PT";
        case OPEN_MANHOLE:
            return "MH";
        case SNATCHING:
            return "SN";
        case DARK_STREET:
            return "DK";
        case FLOODING:
            return "FL";
        case CONSTRUCTION:
            return "CN";
        case ROAD_BLOCKAGE:
            return "RB";
        case ACCIDENT:
            return "AC";
        default:
            return "??";
    }
}

//status name
inline std::string getHazardStatusName(int status){
    switch(status){
        case HAZARD_ACTIVE:
            return "Active";
        case HAZARD_FIXED:
            return "Fixed";
        case HAZARD_EXPIRED:
            return "Expired";
        case HAZARD_UNDONE:
            return "Undone";
        case HAZARD_REMOVED:
            return "Removed";
        default:
            return "Unknown";
    }
}

//check whether hazard is tested
inline bool isTrustedHazard(const HazardRec& hazard, const ConfigRec& config){
    return isActiveHazard(hazard) && hazard.confirms >= config.slot[CFG_MIN_CONFIRMS];
}

//calculate expiry time
inline int64_t calculateExpiry(int64_t now, const ConfigRec& config){
    return now + static_cast<int64_t>(config.slot[CFG_EXPIRY_HOURS]) * 3600;
}

//check whether hazard has expired
inline bool shouldExpire(const HazardRec& hazard, int64_t now){
    return isActiveHazard(hazard) && hazard.expiresAt <= now;
}

//check agr hazard undo hoskta ha (allowed when hazard is  active, current user is reporter and no one has confirmed it has fixed)
inline bool canUndoHazard(const HazardRec& hazard, uint32_t userId){
    return isActiveHazard(hazard) && hazard.reporterId == userId && hazard.confirms == 0 && hazard.fixedVotes == 0;
}