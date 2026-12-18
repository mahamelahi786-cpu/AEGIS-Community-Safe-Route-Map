#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include "server/ds/stack.h"
#include "server/hazard/hazard_store.h"
#include "server/ds/merge_sort.h"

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

            if(canUndoHazard(hazard, hazard.reporterId)){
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

            if(!canUndoHazard(hazard, userId) || shouldExpire(hazard, now)){
                stack.pop();
                continue;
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
