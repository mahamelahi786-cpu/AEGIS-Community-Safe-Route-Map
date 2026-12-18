#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "server/ds/heap.h"
#include "server/hazard/hazard_store.h"

struct ExpiryEntry{
    uint32_t hazardId;
    int64_t expiresAt;
};

struct ExpiryCompare{
    bool operator()(const ExpiryEntry& a, const ExpiryEntry& b) const{
        if(a.expiresAt == b.expiresAt){
            return a.hazardId > b.hazardId;
        }
        return a.expiresAt > b.expiresAt;
    }
};

class ExpiryManager{
private:
    Heap<ExpiryEntry, ExpiryCompare> heap;
public:
    bool empty() const{
        return heap.empty();
    }

    int size() const{
        return heap.size();
    }

    void clear(){
        heap.clear();
    }

    bool schedule(const HazardRec& hazard){
        if(hazard.id == 0 || !isActiveHazard(hazard)){
            return false;
        }
        ExpiryEntry entry{

        };

        entry.hazardId = hazard.id;
        entry.expiresAt = hazard.expiresAt;
        heap.push(entry);
        return true;
    }

    bool rebuild(HazardStore& store, std::string& err){
        std::vector<ExpiryEntry> entries;

        for(uint32_t i = 0; i < store.count(); i++){
            HazardRec hazard{

            };

            if(!store.get(i + 1, hazard)){
                err = "Cannot read hazard record";
                return false;
            }

            if(isActiveHazard(hazard)){
                ExpiryEntry entry{};

                entry.hazardId = hazard.id;
                entry.expiresAt = hazard.expiresAt;
                entries.push_back(entry);
            }
        }
        heap = Heap<ExpiryEntry, ExpiryCompare>(entries);
        err.clear();
        return true;
    }

    bool getNextDue(HazardStore& store, int64_t now, HazardRec& result, std::string& err){
        err.clear();
        while(!heap.empty()){
            ExpiryEntry entry = heap.top();
            if(entry.expiresAt > now){
                return false;
            }

            HazardRec hazard{

            };

            if(!store.get(entry.hazardId, hazard)){
                err = "Cannot read scheduled hazard";
                return false;
            }

            if(!isActiveHazard(hazard) ||
                hazard.expiresAt != entry.expiresAt){

                heap.pop();
                continue;
            }

            result = hazard;
            return true;
        }

        return false;
    }

    bool removeProcessed(const HazardRec& hazard){
        if(heap.empty()){
            return false;
        }
        ExpiryEntry entry = heap.top();
        if(entry.hazardId != hazard.id || entry.expiresAt != hazard.expiresAt){
            return false;
        }
        return heap.pop();
    }
};