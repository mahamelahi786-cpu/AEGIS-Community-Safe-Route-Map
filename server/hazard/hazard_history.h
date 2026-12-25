#pragma once
#include <cstdint>
#include <map>
#include <string>
#include "server/ds/linked_list.h"
#include "server/storage/event_log.h"
#include "server/common/event_types.h"

class HazardHistory{
private:
    std::map<uint32_t, DoublyLinkedList<EventRec>> hazardHistory;
    std::map<uint32_t, DoublyLinkedList<EventRec>> userHistory;

    uint32_t lastProcessedSeq = 0;

    //check if event belongs to a hazard
    bool isHazardEvent(int type) const{
        return type == EV_REPORT || type == EV_CONFIRM || type == EV_FIXED_VOTE || type == EV_EXPIRED || type == EV_UNDO || type == EV_REMOVED || type == EV_RESTORE;
    }

    //check if event belongs to user's activity
    bool isUserEvent(int type) const{
        return type == EV_REPORT || type == EV_CONFIRM || type == EV_FIXED_VOTE;
    }

public:
    void clear(){
        hazardHistory.clear();
        userHistory.clear();
        lastProcessedSeq = 0;
    }

    uint32_t getLastProcessedSeq() const{
        return lastProcessedSeq;
    }

    //read new events and update both histories
    bool sync(EventLog& log, std::string& err){
        uint32_t latestSeq = log.lastSeq();

        if(latestSeq < lastProcessedSeq){
            clear();
        }

        for(uint64_t seq = static_cast<uint64_t>(lastProcessedSeq) + 1; seq <= latestSeq; seq++){
            EventRec event{};

            if(!log.read(static_cast<uint32_t>(seq), event)){
                err = "Cannot read history event";
                return false;
            }

            if(event.seq != seq){
                err = "Invalid history event sequence";
                return false;
            }

            if(isHazardEvent(event.evType)){
                if(event.targetId == 0){
                    err = "Invalid hazard history ID";
                    return false;
                }

                if(isUserEvent(event.evType) && event.actorId == 0){
                    err = "Invalid user history ID";
                    return false;
                }

                hazardHistory[event.targetId].push_back(event);

                if(isUserEvent(event.evType)){
                    userHistory[event.actorId].push_back(event);
                }
            }

            lastProcessedSeq = event.seq;
        }

        err.clear();
        return true;
    }

    //rebuild complete history after restart
    bool rebuild(EventLog& log, std::string& err){
        clear();
        return sync(log, err);
    }

    //get history of a particular hazard
    const DoublyLinkedList<EventRec>* getHazardHistory(uint32_t hazardId) const{
        auto it = hazardHistory.find(hazardId);

        if(it == hazardHistory.end()){
            return nullptr;
        }

        return &it->second;
    }

    //get reports and votes made by a particular user
    const DoublyLinkedList<EventRec>* getUserHistory(uint32_t userId) const{
        auto it = userHistory.find(userId);

        if(it == userHistory.end()){
            return nullptr;
        }

        return &it->second;
    }

    //check previous votes using hazard history
    bool hasVoted(uint32_t hazardId, uint32_t userId, int eventType) const{
        const auto* history = getHazardHistory(hazardId);

        if(history == nullptr){
            return false;
        }

        return history->contains_if([userId, eventType](const EventRec& event){
            return event.actorId == userId && event.evType == eventType;
        });
    }
};
