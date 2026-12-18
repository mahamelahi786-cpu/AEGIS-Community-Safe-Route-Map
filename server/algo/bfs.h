#pragma once

#include <vector>
#include <utility>
#include <algorithm>
#include <cstdint>
#include "server/ds/grid.h"

struct RouteResult{
    bool found = false;
    std::vector<std::pair<int, int>> path;
    int steps = 0;
    int maxRisk = 0;
    int hazardCells = 0;
    std::vector<uint32_t> hazardIds;
};

//find shortest path with optional risk restriction
inline RouteResult bfsRoute(const Grid& grid, int startX, int startY, int endX, int endY, int riskLimit = -1){
    RouteResult result;

    if(!grid.isTraversable(startX, startY) || !grid.isTraversable(endX, endY)){
        return result;
    }

    int width = grid.getWidth();
    int totalCells = grid.size();

    int start = startY * width + startX;
    int end = endY * width + endX;

    std::vector<bool> visited(totalCells, false);
    std::vector<int> parent(totalCells, -1);

    //vector used as fifo queue
    std::vector<int> queue;
    size_t head = 0;

    queue.push_back(start);
    visited[start] = true;

    while(head < queue.size()){
        int current = queue[head];
        head++;
        if(current == end){
            break;
        }

        int x = current % width;
        int y = current / width;

        auto neighbours = grid.getNeighbours(x, y);

        for(const auto& neighbour : neighbours){
            int nx = neighbour.first;
            int ny = neighbour.second;
            int next = ny * width + nx;

            if(visited[next]){
                continue;
            }

            //destination is allowed even if risky
            if(riskLimit >= 0 && next != end && grid.getRisk(nx, ny) > riskLimit){
                continue;
            }

            visited[next] = true;
            parent[next] = current;

            queue.push_back(next);
        }
    }

    if(!visited[end]){
        return result;
    }

    //reconstruct path from destination to start
    int current = end;
    while(current != -1){

        int x = current % width;
        int y = current / width;

        result.path.push_back({x, y});
        current = parent[current];
    }

    std::reverse(result.path.begin(), result.path.end());

    result.found = true;
    result.steps = static_cast<int>(result.path.size()) - 1;

    //calculate risk and hazards along the route
    for(const auto& cell : result.path){
        int x = cell.first;
        int y = cell.second;

        int risk = grid.getRisk(x, y);
        result.maxRisk = std::max(result.maxRisk, risk);

        bool hasHazard = false;

        for(int type = 1; type <= 8; type++){
            uint32_t id = grid.getActiveHazard(x, y, type);
            if(id != 0){
                result.hazardIds.push_back(id);
                hasHazard = true;
            }
        }

        if(hasHazard){
            result.hazardCells++;
        }
    }
    return result;
}