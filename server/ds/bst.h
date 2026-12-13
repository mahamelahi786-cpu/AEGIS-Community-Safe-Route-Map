#ifndef AEGIS_BST_H
#define AEGIS_BST_H

#include <string>
#include <vector>
#include <cctype>

class BST{
private:

    struct Node{
        std::string key;
        std:: string name;
        int placeId;
        Node* left;
        Node* right;

        Node(const std::string& key, const std::string& name, int placeId){
            this->key = key;
            this->name = name;
            this->placeId = placeId;
            left = nullptr;
            right = nullptr;
        }
    };

    Node* root;

    std::string to_Lower_case(std::string text){
        for (char& ch:text){
            ch = static_cast<char>(std::tolower(static_cast<unsigned char> (ch)));
        }
        return text;
    }

    Node* findNode(Node* current, const std::string& key){
        if(current == nullptr){
            return nullptr;
        }
        if(current->key == key){
            return current;
        }
        if(key < current->key){
            return findNode(current->left, key);
        }

        return findNode(current->right, key);
    }

    Node* insertNode(Node* current, const std::string& key, const std::string& name, int placeId){

        if(current == nullptr){
            return new Node(key, name, placeId);
        }

        if(key < current->key){
            current->left = insertNode(current->left, key, name, placeId);
        }
        else if(key > current->key){
            current->right = insertNode(current->right, key, name, placeId);
        }
        return current;
    }

    Node* findMin(Node* current){
        while(current->left != nullptr){
            current = current->left;
        }
        return current;
    }

    Node* deleteNode(Node* current, const std::string& key){

        if(current == nullptr){
            return nullptr;
        }

        if(key < current->key){
            current->left = deleteNode(current->left, key);
        }
        else if(key > current->key){
            current->right = deleteNode(current->right, key);
        }
        else{

            // Case 1 and 2 No child or one right child
            if(current->left == nullptr){
                Node* temp = current->right;
                delete current;
                return temp;
            }

            // Case 2: One left child
            if(current->right == nullptr){
                Node* temp = current->left;
                delete current;
                return temp;
            }

            // Case 3: Two children
            Node* successor = findMin(current->right);
            current->key = successor->key;
            current->name = successor->name;
            current->placeId = successor->placeId;

            current->right = deleteNode(current->right, current->key);
        }

        return current;
    }

    void inorder(Node* current, std::vector<std::string>& result){
        if(current == nullptr){
            return;
        }
        inorder(current->left, result);
        result.push_back(current->name);
        inorder(current->right, result);
    }

    void prefixSearchHelper(
        Node* current,
        const std::string& prefix,
        std::vector<std::string>& result,
        int limit){

        if(current == nullptr || static_cast<int>(result.size()) >= limit){
            return;
        }

        // Check left subtree if it may contain matches
        if(current->key >= prefix){
            prefixSearchHelper(current->left, prefix, result, limit);
        }

        if(static_cast<int>(result.size()) >= limit){
            return;
        }

        // Check whether current name starts with prefix
        bool matches = current->key.compare(0, prefix.size(), prefix) == 0;

        if(matches){
            result.push_back(current->name);
        }

        // Check right subtree if it may contain matches
        if(current->key < prefix || matches){
            prefixSearchHelper(current->right, prefix, result, limit);
        }
    }

    void deleteTree(Node* current){
        if(current == nullptr){
            return;
        }
        deleteTree(current->left);
        deleteTree(current->right);
        delete current;
    }
public:

    BST(){
        root = nullptr;
    }

    ~BST(){
        deleteTree(root);
    }

    // Prevent shallow copying
    BST(const BST& other) = delete;
    BST& operator=(const BST& other) = delete;

    bool empty(){
        return root == nullptr;
    }

    // Insert a new place
    bool insert(const std::string& name, int placeId){

        if(name.empty() || placeId < 0){
            return false;
        }
        std::string key = to_Lower_case(name);
        // Reject duplicate names
        if(findNode(root, key) != nullptr){
            return false;
        }

        root = insertNode(root, key, name, placeId);
        return true;
    }

    // Check whether a place exists
    bool contains(const std::string& name){

        std::string key = to_Lower_case(name);
        return findNode(root, key) != nullptr;
    }

    // Return place ID, or -1 if not found
    int search(const std::string& name){

        std::string key = to_Lower_case(name);
        Node* found = findNode(root, key);
        if(found == nullptr){
            return -1;
        }

        return found->placeId;
    }

    // Remove a place by name
    bool remove(const std::string& name){

        std::string key = to_Lower_case(name);
        if(findNode(root, key) == nullptr){
            return false;
        }
        root = deleteNode(root, key);
        return true;
    }

    // Return names in alphabetical order
    std::vector<std::string> inOrder(){

        std::vector<std::string> result;
        inorder(root, result);
        return result;
    }

    // Return a maximum of 10 matching names
    std::vector<std::string> prefixSearch(
        const std::string& prefix, int limit = 10){
        std::vector<std::string> result;
        if(limit <= 0){
            return result;
        }
        if(limit > 10){
            limit = 10;
        }
        std::string key = to_Lower_case(prefix);
        prefixSearchHelper(root, key, result, limit);
        return result;
    }

    void clear(){
        deleteTree(root);
        root = nullptr;
    }
};
#endif