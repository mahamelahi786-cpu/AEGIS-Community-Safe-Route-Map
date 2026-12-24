#pragma once

#include <vector>
#include <utility>
#include <algorithm>
#include "server/ds/grid.h"
#include "server/ds/stack.h"

struct HazardCluster{
    int id = 0;
    int size = 0;
    int totalRisk = 0;
    int minX = 0;
    int minY = 0;
    int maxX = 0;
    int maxY = 0;
    std::vector<std::pair<int, int>> cells;
};

// find connected risky cells using DFS
inline std::vector<HazardCluster> findHazardClusters(const Grid& grid){
    std::vector<HazardCluster> clusters;

    if(grid.empty()){
        return clusters;
    }

    int width = grid.getWidth();
    int height = grid.getHeight();

    std::vector<bool> visited(grid.size(), false);

    for(int y = 0; y < height; y++){
        for(int x = 0; x < width; x++){

            int index = y * width + x;

            if(visited[index] || !grid.isTraversable(x, y) || grid.getRisk(x, y) < 1){
                continue;
            }

            HazardCluster cluster;

            cluster.id = clusters.size() + 1;

            cluster.minX = x;
            cluster.maxX = x;
            cluster.minY = y;
            cluster.maxY = y;

            Stack<std::pair<int, int>> stack;

            stack.push({x, y});
            visited[index] = true;

            // visit all connected risky cells
            while(!stack.empty()){

                std::pair<int, int> current = stack.top();
                stack.pop();

                int cx = current.first;
                int cy = current.second;

                cluster.cells.push_back(current);
                cluster.size++;
                cluster.totalRisk += grid.getRisk(cx, cy);

                // update bounding box
                cluster.minX = std::min(cluster.minX, cx);
                cluster.maxX = std::max(cluster.maxX, cx);
                cluster.minY = std::min(cluster.minY, cy);
                cluster.maxY = std::max(cluster.maxY, cy);

                auto neighbours = grid.getNeighbours(cx, cy);

                for(const auto& neighbour : neighbours){

                    int nx = neighbour.first;
                    int ny = neighbour.second;

                    int nextIndex = ny * width + nx;

                    if(visited[nextIndex] || grid.getRisk(nx, ny) < 1){
                        continue;
                    }

                    visited[nextIndex] = true;
                    stack.push({nx, ny});
                }
            }

            clusters.push_back(cluster);
        }
    }

    return clusters;
}