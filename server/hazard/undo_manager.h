#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include "server/ds/stack.h"
#include "server/hazard/hazard_store.h"
#include "server/ds/merge_sort.h"
#include "server/storage/event_log.h"
#include "server/common/event_types.h"

struct UndoCompare{
    bool operator()(const HazardRec& a, const HazardRec& b) const{
        if(a.lastSeq == b.lastSeq){
            return a.id < b.id;
        }

        return a.lastSeq < b.lastSeq;
    }
};

class UndoManager{
private:
    std::vector<Stack<uint32_t>> userStacks;
public:
    bool recordReport(const HazardRec& hazard){
        if(hazard.id == 0 || hazard.reporterId == 0 || !isActiveHazard(hazard)){
            return false;
        }
        uint32_t userId = hazard.reporterId;
        if(userId > userStacks.size()){
            userStacks.resize(userId);
        }
        userStacks[userId - 1].push(hazard.id);
        return true;
    }

    int size(uint32_t userId) const{
        if(userId == 0 || userId > userStacks.size()){
            return 0;
        }

        return userStacks[userId - 1].size();
    }

    void clear(){
        userStacks.clear();
    }

    //rebuild undo stacks according to latest report or restore order
    bool rebuild(HazardStore& store, std::string& err){
        std::vector<HazardRec> eligibleHazards;
        for(uint32_t i = 0; i < store.count(); i++){
            HazardRec hazard{};

            if(!store.get(i + 1, hazard)){
                err = "Cannot read hazard record";
                return false;
            }

            if(isActiveHazard(hazard)){
                eligibleHazards.push_back(hazard);
            }
        }

        MergeSort<HazardRec, UndoCompare>::sort(eligibleHazards);
        UndoManager temp;
        for(const HazardRec& hazard : eligibleHazards){
            if(!temp.recordReport(hazard)){
                err = "Cannot rebuild undo stack";
                return false;
            }
        }
        userStacks.swap(temp.userStacks);
        err.clear();
        return true;
    }

    //rebuild undo stacks using report and restore event order
    bool rebuild(HazardStore& store, EventLog& log, std::string& err){
        err.clear();
        std::vector<uint32_t> activationSeq(store.count(), 0);

        for(uint64_t seq = 1; seq <= log.lastSeq(); seq++){
            EventRec event{};

            if(!log.read(static_cast<uint32_t>(seq), event)){
                err = "Cannot read event history";
                return false;
            }

            if(event.evType == EV_REPORT || event.evType == EV_RESTORE){
                if(event.targetId == 0 || event.targetId > store.count()){
                    err = "Invalid hazard in event history";
                    return false;
                }

                activationSeq[event.targetId - 1] = event.seq;
            }
        }

        std::vector<HazardRec> activeHazards;

        for(uint32_t i = 0; i < store.count(); i++){
            HazardRec hazard{};

            if(!store.get(i + 1, hazard)){
                err = "Cannot read hazard record";
                return false;
            }

            if(isActiveHazard(hazard)){
                if(activationSeq[i] == 0){
                    err = "Missing report or restore event";
                    return false;
                }

                hazard.lastSeq = activationSeq[i];
                activeHazards.push_back(hazard);
            }
        }

            MergeSort<HazardRec, UndoCompare>::sort(activeHazards);

        UndoManager temp;

        for(const HazardRec& hazard : activeHazards){
            if(!temp.recordReport(hazard)){
                err = "Cannot rebuild undo stack";
                return false;
            }
        }

        userStacks.swap(temp.userStacks);

        return true;
    }

    bool getNextUndo(HazardStore& store, uint32_t userId, int64_t now, HazardRec& result, std::string& err){
        err.clear();

        if(userId == 0 || userId > userStacks.size()){
            return false;
        }
        Stack<uint32_t>& stack = userStacks[userId - 1];

        while(!stack.empty()){
            uint32_t id = stack.top();
            HazardRec hazard{};

            if(!store.get(id, hazard)){
                err = "Cannot read hazard record";
                return false;
            }
            //skip inactive or expired hazards
            if(!isActiveHazard(hazard) || shouldExpire(hazard, now)){
                stack.pop();
                continue;
            }
            //check whether latest active report can be undone
            if(!canUndoHazard(hazard, userId)){
                err = "Others already confirmed or voted on this report, so it cannot be undone";
                return false;
            }

            result = hazard;
            return true;
        }

        return false;
    }

    bool removeProcessed(uint32_t userId, uint32_t hazardId){
        if(userId == 0 || userId > userStacks.size()){
            return false;
        }
        Stack<uint32_t>& stack = userStacks[userId - 1];
        if(stack.empty() || stack.top() != hazardId){
            return false;
        }
        return stack.pop();
    }
};
