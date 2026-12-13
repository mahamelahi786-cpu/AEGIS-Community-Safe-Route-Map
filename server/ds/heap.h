#ifndef AEGIS_HEAP_H
#define AEGIS_HEAP_H

#include<queue>
#include <vector>
#include <functional>
#include <stdexcept>

template<typename T, typename Compare = std::less<T>>
class Heap{
private:
    std::priority_queue<T, std::vector<T>, Compare> data;
public:
    Heap(){
    }
    
    Heap(const std::vector<T>& values) : data(Compare(), values){

    }
    
    bool empty() const{
        return data.empty();
    }

    int size() const{
        return data.size();
    }

    void push(const T& value){
        data.push(value);
    }

    bool pop(){
        if (empty()){
            return false;
        }
        data.pop();
        return true;
    }

    T top() const{
        if(empty()){
            throw std::underflow_error("The heap is empty");
        }
        return data.top();
    }

    void clear(){
        data = std::priority_queue<T, std::vector<T>, Compare>();
    }

    

};

#endif