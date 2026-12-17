#ifndef AVL_H
#define AVL_H

#include <iostream>
#include <algorithm>
#include <vector>
#include <cstdint>

class AVLTree{
private:
    struct Node{
        uint32_t userId;
        int reputation;
        int height;

        Node* left;
        Node* right;

        Node(uint32_t id, int rep){
            userId = id;
            reputation = rep;
            height = 1;
            left = nullptr;
            right = nullptr;
        }
    };

    Node* root = nullptr;

    int getHeight(Node* node) const{
        if(node == nullptr){
            return 0;
        }
        return node->height;
    }

    void updateHeight(Node* node){
        if(node != nullptr){
            node->height = 1 + std::max(getHeight(node->left),getHeight(node->right));
        }
    }

    int getBalance(Node* node) const{
        if(node == nullptr){
            return 0;
        }
        return getHeight(node->left) - getHeight(node->right);
    }

    Node* rightRotate(Node* y){
        Node* x = y->left;
        Node* temp = x->right;
        x->right = y;
        y->left = temp;
        updateHeight(y);
        updateHeight(x);
        return x;
    }

    Node* leftRotate(Node* x){
        Node* y = x->right;
        Node* temp = y->left;
        y->left = x;
        x->right = temp;
        updateHeight(x);
        updateHeight(y);
        return y;
    }

    Node* rebalance(Node* node){
        if(node == nullptr){
            return nullptr;
        }
        updateHeight(node);
        int balance = getBalance(node);

        if(balance > 1){
            if(getBalance(node->left) < 0){
                node->left = leftRotate(node->left);
            }
            return rightRotate(node);
        }

        if(balance < -1){
            if(getBalance(node->right) > 0){
                node->right = rightRotate(node->right);
            }
            return leftRotate(node);
        }
        return node;
    }

    // compare users using reputation and user ID
    bool isSmaller(int rep, uint32_t id, const Node* node) const{
        if(rep != node->reputation){
            return rep < node->reputation;
        }

        return id > node->userId;
    }

    // Insert user and balance the tree
    Node* insertNode(Node* node, uint32_t id, int rep, bool& inserted){
        if(node == nullptr){
            inserted = true;
            return new Node(id, rep);
        }
        if(node->userId == id && node->reputation == rep){
            return node;
        }
        if(isSmaller(rep, id, node)){
            node->left = insertNode(node->left, id, rep, inserted);
        }
        else{
            node->right = insertNode(node->right, id, rep, inserted);
        }
        return rebalance(node);
    }

    Node* findNode(Node* node, uint32_t id, int rep) const{
        if(node == nullptr){
            return nullptr;
        }
        if(node->userId == id && node->reputation == rep){
            return node;
        }
        if(isSmaller(rep, id, node)){
            return findNode(node->left, id, rep);
        }
        return findNode(node->right, id, rep);
    }


    Node* findMin(Node* node) const{
        while(node !=nullptr && node->left != nullptr){
            node = node -> left;
        }
        return node;
    }

    //delete and balance 
    Node* removeNode(Node* node, uint32_t id, int rep, bool& removed){
        if(node == nullptr){
            return nullptr;
        }

        if(node->userId == id && node->reputation == rep){
            removed = true;
        

            if(node->left == nullptr){
                Node* temp = node->right;
                delete node;
                return temp;
            }

            if(node->right == nullptr){
                Node* temp = node->left;
                delete node;
                return temp;
            }

            Node* successor = findMin(node->right);
            node->userId = successor->userId;
            node->reputation = successor->reputation;
            node->right = removeNode(node->right, successor->userId, successor->reputation, removed);
    }else if(isSmaller(rep, id, node)){
        node -> left = removeNode(node->left, id, rep, removed);

    }else{
        node->right = removeNode(node->right, id, rep, removed);
    }
    return rebalance(node);
}

    //get users from highest to lowest reputation
    void reverseInOrder(Node* node, std::vector<uint32_t>& result, size_t limit) const{
        if(node == nullptr || result.size() >= limit){
            return;
        }
        reverseInOrder(node->right, result, limit);
        if(result.size() >= limit){
            return;
        }
        result.push_back(node->userId);
        reverseInOrder(node->left, result, limit);
    }

    // check heights and balance of all nodes
    int checkBalance(Node* node) const{
        if(node == nullptr){
            return 0;
        }
        int leftHeight = checkBalance(node->left);
        int rightHeight = checkBalance(node->right);
        if(leftHeight == -1 || rightHeight == -1){
            return -1;
        }
        int balance = leftHeight - rightHeight;
        if(balance > 1 || balance < -1){
            return -1;
        }
        int actualHeight = 1 + std::max(leftHeight, rightHeight);
        if(node->height != actualHeight){
            return -1;
        }
        return actualHeight;
    }

    //free all nodes
    void deleteTree(Node* node){
        if(node == nullptr){
            return;
        }
        deleteTree(node->left);
        deleteTree(node->right);
        delete node;
    }

    public:
    AVLTree() {

    };

    //copy constructor-avl ki copy bnane sa rokta hai 
    AVLTree(const AVLTree&) = delete;
    //copy assignment opeartor sa ruka ga
    AVLTree& operator=(const AVLTree&) = delete;

    ~AVLTree(){
        deleteTree(root);
    }

    bool empty() const{
        return root == nullptr;
    }

    int height() const{
        return getHeight(root);
    }

    bool insert(uint32_t id, int rep){
        if(id == 0){
            return false;
        }
        bool inserted = false;
        root = insertNode(root, id, rep, inserted);
        return inserted;
    }

    bool contains(uint32_t id, int rep) const{
        return findNode(root, id, rep) != nullptr;
    }

    bool remove(uint32_t id, int rep){
        bool removed = false;
        root = removeNode(root, id, rep, removed);
        return removed;
    }

    std::vector<uint32_t> topUsers(size_t limit = 10) const{
        std::vector<uint32_t> result;
        reverseInOrder(root, result, limit);
        return result;
    }

    bool isBalanced() const{
        return checkBalance(root) != -1;
    }

    void clear(){
        deleteTree(root);
        root = nullptr;
    }
};

#endif