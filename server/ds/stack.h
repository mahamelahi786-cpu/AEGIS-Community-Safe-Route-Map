#ifndef AEGIS_STACK_H
#define AEGIS_STACK_H
#include <stdexcept>

template <typename T>
class Stack{
private:
    T* data;
    int capacity;
    int count;
    void resize(){
        int new_capacity = 2*capacity;
        T* new_data = new T [new_capacity];
        for (int i =0; i<count; i++){
            new_data[i] = data[i];
        } 
        delete[] data;
        data = new_data;
        capacity = new_capacity;
    }
public:
    Stack(){
        capacity = 10;
        count = 0;
        data = new T[capacity];
    }

    Stack(const Stack<T> &other){
        capacity = other.capacity;
        count = other.count;
        data = new T[capacity];
        for (int i=0; i<count; i++){
            data[i] = other.data[i];
        }
    }

    Stack<T>& operator=(const Stack<T>& other){
        if (this == & other){
            return *this;
        }
        T * temp = new T[other.capacity];
        for (int i=0; i<other.count; i++){
            temp[i] = other.data[i];
        }
        delete [] data;
        data = temp;
        count = other.count;
        capacity = other.capacity;
        return *this;
    }

    ~Stack(){
        delete[] data;
    }

    bool empty() const{
        return count==0;
    }

    int size() const{
        return count;
    }

    void push(const T& value){
        if (count==capacity){
            resize();
        }
        data[count] = value;
            count++;
    }

    bool pop(){
        if (empty()==true){
            return false;
        }
        count--;
        return true;
    }

    T top() const{
        if (empty()== true){
        throw std::underflow_error("The stack is empty!");
        }
        return data[count - 1];   
    }
};

#endif
