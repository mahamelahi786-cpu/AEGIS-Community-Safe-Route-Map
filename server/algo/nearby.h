#pragma once
#include <vector>
#include <cstdint>
#include "server/ds/grid.h"
#include "server/hazard/hazard_rules.h"

struct NearbyHazard{
    uint32_t id;
    int x;
    int y;
    int distance;
};

//find active hazards within given walking steps
inline std::vector<NearbyHazard> findNearbyHazards(const Grid& grid, int startX, int startY, int maxSteps){

    std::vector<NearbyHazard> result;

    if(!grid.isTraversable(startX, startY) || maxSteps < 0){
        return result;
    }

    int width = grid.getWidth();
    int totalCells = grid.size();

    int start = startY * width + startX;

    std::vector<int> distance(totalCells, -1);

    std::vector<int> queue;
    size_t head = 0;

    queue.push_back(start);
    distance[start] = 0;

    while(head < queue.size()){
        int current = queue[head];
        head++;
        int x = current % width;
        int y = current / width;

        int currentDistance = distance[current];

        //collect all active hazards in current cell
        for(int type = POTHOLE; type <= ACCIDENT; type++){

            uint32_t id = grid.getActiveHazard(x, y, type);

            if(id != 0){
                result.push_back({id, x, y, currentDistance});
            }
        }

        //do not explore beyond given steps
        if(currentDistance >= maxSteps){
            continue;
        }

        auto neighbours = grid.getNeighbours(x, y);

        for(const auto& neighbour : neighbours){

            int nx = neighbour.first;
            int ny = neighbour.second;

            int next = ny * width + nx;

            if(distance[next] != -1){
                continue;
            }

            distance[next] = currentDistance + 1;
            queue.push_back(next);
        }
    }

    return result;
}