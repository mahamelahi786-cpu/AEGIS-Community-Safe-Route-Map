#ifndef AEGIS_LINKED_LIST_H
#define AEGIS_LINKED_LIST_H
#include <list>
template <typename T>
class DoublyLinkedList{
private:    
    std::list<T> data;

public:
    bool empty() const{
        return data.empty();
    }

    int size() const{
        return data.size();
    }

    void push_back(const T& value){
        data.push_back(value);
    }

    void push_front(const T& value){
        data.push_front(value);
    }

    bool contains(const T& value) const{
        for (const T& item : data){
            if (item == value){
                return true;
            }
        }
        return false;
    }

    bool remove(const T& value){
        for (auto iterator = data.begin(); iterator != data.end(); iterator++){
            if (*iterator == value){
                data.erase(iterator);
                return true;
            }
        }
        return false;
    }

    void clear(){
        data.clear();
    }

    auto begin() const{
        return data.cbegin();
    }

    auto end() const{
        return data.cend();
    }

    auto rbegin() const{
        return data.crbegin();
    }

    auto rend() const{
        return data.crend();
    }

    auto erase(typename std::list<T>::const_iterator position){
        return data.erase(position);
    }
    
    template <typename Condition>
    bool contains_if(Condition check) const{
        for (const T& item: data){
            if (check(item)){
                return true;
            }
        }
        return false;
    }
};

#endif