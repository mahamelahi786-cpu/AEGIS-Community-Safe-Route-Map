#ifndef AEGIS_MERGE_SORT_H
#define AEGIS_MERGE_SORT_H

#include <vector>
#include <functional>

template<typename T, typename Compare = std::less<T>>
class MergeSort{
private:
    static void mergeSort(std::vector<T>& data, std::vector<T>& temp, int left, int right, Compare& comp){
        if (left>=right){
            return;
        }
        int mid= left+(right-left)/2;
        mergeSort(data, temp, left, mid, comp);
        mergeSort(data, temp, mid+1,right, comp);
        merge(data, temp, left, mid, right, comp);
    }

    static void merge(std::vector<T>& data, std::vector<T>& temp, int left, int mid, int right, Compare& comp){
        int i=left;
        int j= mid+1;
        int k=left;
        while(i<=mid && j<=right){
           if(!comp(data[j], data[i])){
            temp[k] = data[i];
            i++;
           }else{
            temp[k] = data[j];
            j++;
           }
           k++;
        }

        while(i<= mid){
            temp[k] = data[i];
            i++;
            k++;
        }

        while(j<=right){
            temp[k] = data[j];
            j++;
            k++; 
        }

        for (int idx=left; idx<= right; idx++){
            data[idx] = temp[idx];
        }
    }

public:
    static void sort(std::vector<T>& data, Compare comp = Compare()){
        if(data.size() <= 1){
            return;
        }

        std::vector<T> temp(data.size());
        mergeSort(data, temp, 0, data.size()-1, comp);
    }
};

#endif