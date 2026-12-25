#pragma once
#include <string>
#include "server/hazard/hazard_history.h"
#include "server/hazard/map_response.h"

//get readable name of history event
inline std::string getHistoryEventName(int type){
    switch(type){
        case EV_REPORT:
            return "Reported";
        case EV_CONFIRM:
            return "Still There";
        case EV_FIXED_VOTE:
            return "Fixed Vote";
        case EV_EXPIRED:
            return "Expired";
        case EV_UNDO:
            return "Undone";
        case EV_REMOVED:
            return "Removed";
        case EV_RESTORE:
            return "Restored";
        default:
            return "Unknown";
    }
}

//convert one history event into JSON
inline std::string buildHistoryEventJson(const EventRec& event){
    std::string name = getHistoryEventName(event.evType);

    if(event.evType == EV_FIXED_VOTE && event.valueC == 1){
        name = "Resolved";
    }

    return JsonWriter()
        .num("seq", event.seq)
        .num("eventType", event.evType)
        .str("event", name)
        .num("hazardId", event.targetId)
        .num("time", event.time)
        .finish();
}

//convert DLL history into JSON array
inline std::string buildHistoryArray(const DoublyLinkedList<EventRec>* history, bool newestFirst){
    std::string result = "[";
    bool first = true;

    if(history != nullptr){
        if(newestFirst){
            for(auto it = history->rbegin(); it != history->rend(); it++){
                if(!first){
                    result += ",";
                }

                first = false;
                result += buildHistoryEventJson(*it);
            }
        }
        else{
            for(const EventRec& event : *history){
                if(!first){
                    result += ",";
                }

                first = false;
                result += buildHistoryEventJson(event);
            }
        }
    }

    result += "]";

    return result;
}

//return hazard details and complete history
inline std::string buildHazardDetailsResponse(const HazardRec& hazard, const HazardHistory& history, const ConfigRec& config, bool isNight, uint32_t userId, bool newestFirst = true){
    const auto* events = history.getHazardHistory(hazard.id);

    if(events == nullptr){
        return errorJson("HISTORY_ERROR", "Cannot find hazard history");
    }

    return JsonWriter()
        .boolean("ok", true)
        .raw("hazard", buildHazardJson(hazard, config, isNight))
        .num("resolvedAt", hazard.resolvedAt)
        .boolean("ownReport", hazard.reporterId == userId)
        .boolean("alreadyConfirmed", history.hasVoted(hazard.id, userId, EV_CONFIRM))
        .boolean("alreadyFixed", history.hasVoted(hazard.id, userId, EV_FIXED_VOTE))
        .num("count", events->size())
        .raw("history", buildHistoryArray(events, newestFirst))
        .finish();
}

//return reports and votes of current user
inline std::string buildUserHistoryResponse(uint32_t userId, const HazardHistory& history, HazardStore& store, const ConfigRec& config, bool isNight, bool newestFirst = true){
    const auto* events = history.getUserHistory(userId);

    std::string reports = "[";
    std::string votes = "[";

    bool firstReport = true;
    bool firstVote = true;

    int reportCount = 0;
    int voteCount = 0;

    auto addActivity = [&](const EventRec& event){
        HazardRec hazard{};

        if(!store.get(event.targetId, hazard)){
            return false;
        }

        if(event.actorId != userId){
            return false;
        }

        std::string activity = JsonWriter()
            .raw("activity", buildHistoryEventJson(event))
            .raw("hazard", buildHazardJson(hazard, config, isNight))
            .finish();

        if(event.evType == EV_REPORT){
            if(hazard.reporterId != userId){
                return false;
            }

            if(!firstReport){
                reports += ",";
            }

            firstReport = false;
            reports += activity;
            reportCount++;
        }
        else if(event.evType == EV_CONFIRM || event.evType == EV_FIXED_VOTE){
            if(!firstVote){
                votes += ",";
            }

            firstVote = false;
            votes += activity;
            voteCount++;
        }
        else{
            return false;
        }

        return true;
    };

    if(events != nullptr){
        if(newestFirst){
            for(auto it = events->rbegin(); it != events->rend(); it++){
                if(!addActivity(*it)){
                    return errorJson("HISTORY_ERROR", "Cannot read user activity");
                }
            }
        }
        else{
            for(const EventRec& event : *events){
                if(!addActivity(event)){
                    return errorJson("HISTORY_ERROR", "Cannot read user activity");
                }
            }
        }
    }

    reports += "]";
    votes += "]";

    return JsonWriter()
        .boolean("ok", true)
        .num("reportCount", reportCount)
        .num("voteCount", voteCount)
        .raw("reports", reports)
        .raw("votes", votes)
        .finish();
}
