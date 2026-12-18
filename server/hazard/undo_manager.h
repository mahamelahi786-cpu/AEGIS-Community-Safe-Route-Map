#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include "server/ds/stack.h"
#include "server/hazard/hazard_store.h"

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

    //this function would retrieve data from binary files and construct undo stack
    bool rebuild(HazardStore& store, std::string& err){
        UndoManager temp;
        for(uint32_t i = 0; i < store.count(); i++){
            HazardRec hazard{

            };

            if(!store.get(i + 1, hazard)){
                err = "Cannot read hazard record";
                return false;
            }

            if(canUndoHazard(hazard, hazard.reporterId)){
                if(!temp.recordReport(hazard)){
                    err = "Cannot rebuild undo stack";
                    return false;
                }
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
