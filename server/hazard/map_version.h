#pragma once
#include <cstdint>
class MapVersion{
private:
    int64_t version;
public:
    explicit MapVersion(int64_t startTime){
        version = startTime * 1000;
    }
    int64_t getVersion() const{
        return version;
    }
    void increment(){
        version++;
    }
    bool isUnchanged(int64_t clientVersion) const{
        return clientVersion == version;
    }
};