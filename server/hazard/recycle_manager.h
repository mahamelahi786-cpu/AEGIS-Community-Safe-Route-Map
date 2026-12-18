#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "server/ds/stack.h"
#include "server/ds/merge_sort.h"
#include "server/hazard/hazard_store.h"

class RecycleManager{
private:
    Stack<uint32_t> recycleStack;

public:
    bool empty() const{
        return recycleStack.empty();
    }

    int size() const{
        return recycleStack.size();
    }

    bool canRestore(const HazardRec& hazard) const{
        return hazard.id != 0 && (hazard.status == HAZARD_UNDONE || hazard.status == HAZARD_REMOVED);
    }

    //add undone or removed hazard to recycle stack
    bool recordRemoval(const HazardRec& hazard){
        if(!canRestore(hazard)){
            return false;
        }
        recycleStack.push(hazard.id);
        return true;
    }

    void clear(){
        while(!recycleStack.empty()){
            recycleStack.pop();
        }
    }

    // jaisa he server restart hoga recycle stack resconstruct karega using our binary records and merge sort
    struct RecycleCompare{
        bool operator()(const HazardRec& a, const HazardRec& b) const{
            if(a.lastSeq == b.lastSeq){
                return a.id < b.id;
            }
            return a.lastSeq < b.lastSeq;
        }
    };

    //rebuild recycle stack from binary records in removal order
    bool rebuild(HazardStore& store, std::string& err){
        std::vector<HazardRec> removedHazards;
        for(uint32_t i = 0; i < store.count(); i++){
        HazardRec hazard{};

            if(!store.get(i + 1, hazard)){
                err = "Cannot read hazard record";
                return false;
            }
            if(canRestore(hazard)){
                removedHazards.push_back(hazard);
            }
        }

        MergeSort<HazardRec, RecycleCompare>::sort(removedHazards);
        RecycleManager temp;

        for(const HazardRec& hazard : removedHazards){
            if(!temp.recordRemoval(hazard)){
                err = "Cannot rebuild recycle stack";
                return false;
            }
        }
        recycleStack = temp.recycleStack;
        err.clear();
        return true;
    }

    bool getNextRestore(HazardStore& store, HazardRec& result, std::string& err){
        err.clear();
        while(!recycleStack.empty()){
            uint32_t id = recycleStack.top();
            HazardRec hazard{};
            if(!store.get(id, hazard)){
                err = "Cannot read hazard record";
                return false;
            }
            if(!canRestore(hazard)){
                recycleStack.pop();
                continue;
            }
            result = hazard;
            return true;
        }
        return false;
    }

    bool removeProcessed(uint32_t hazardId){
        if(recycleStack.empty() ||  recycleStack.top() != hazardId){
            return false;
        }
        return recycleStack.pop();
    }
    
};