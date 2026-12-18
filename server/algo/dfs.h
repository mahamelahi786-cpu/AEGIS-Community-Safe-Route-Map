#pragma once

#include <vector>
#include "server/ds/grid.h"
#include "server/ds/stack.h"

//check if destination is reachable within risk limit
inline bool dfsReachable(const Grid& grid, int startX, int startY, int endX, int endY, int riskLimit){
    if(!grid.isTraversable(startX, startY) || !grid.isTraversable(endX, endY)){
        return false;
    }

    int width = grid.getWidth();
    int start = startY * width + startX;
    int end = endY * width + endX;

    std::vector<bool> visited(grid.size(), false);
    Stack<int> stack;

    stack.push(start);
    visited[start] = true;

    while(!stack.empty()){
        int current = stack.top();
        stack.pop();

        if(current == end){
            return true;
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

            if(next != end && grid.getRisk(nx, ny) > riskLimit){
                continue;
            }

            visited[next] = true;
            stack.push(next);
        }
    }
    return false;
}