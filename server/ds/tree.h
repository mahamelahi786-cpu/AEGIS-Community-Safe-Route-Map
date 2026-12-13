#ifndef AEGIS_TREE_H
#define AEGIS_TREE_H

#include <vector>
#include<string>
#include<queue>

class AreaTree{
private:
    struct Node{
        int id;
        std::string name;
        std::string type;
        std::vector<Node*> children;

        Node(int id, const std::string& name, const std::string& type){
            this->id = id;
            this->name = name;
            this->type = type;
        }
    };

    Node* root;

    void deleteTree(Node* current){
        if(current == nullptr){
            return;
        }
        for(Node* child: current->children){
            deleteTree(child);
        }
        delete current;
    }

    void preorder(Node* current, std::vector<int>& result){
        if (current == nullptr){
            return;
        }
        result.push_back(current->id);
        for(Node* child : current->children){
            preorder(child, result);
        }
    }

    Node* findNode(Node* current, int id){
        if (current == nullptr){
            return nullptr;
        }
        if(current->id == id){
            return current;
        }
        for(Node* child : current->children){
            Node* found = findNode(child, id);

            if (found != nullptr){
                return found;
            }
        }
        return nullptr;
    }

    void postorder(Node* current, std::vector<int>& result){
        if(current == nullptr){
            return;
        }

        for(Node* child: current->children){
            postorder(child, result);
        }
        result.push_back(current->id);
    }
public:
    AreaTree(){
        root = new Node(0, "AEGIS CITY", "city");
    }


    bool addChild(int parentId, int id, const std::string& name, const std::string& type){
        Node* found_parent = findNode(root, parentId);
        if(found_parent == nullptr){ // did not found parent
            return false;
        }
        if(findNode(root, id) != nullptr){
            return false;
        }
        Node* newNode = new Node(id, name, type);

    try{
        found_parent->children.push_back(newNode);
    }
    catch(...){
        delete newNode;
        throw;
    }
    return true;
}

    ~AreaTree(){
        deleteTree(root);
    }

    AreaTree(const AreaTree& other) = delete;

    AreaTree& operator=(const AreaTree& other) = delete;

    std::vector<int> preOrder(){
        std::vector<int> result;
        preorder(root, result);
        return result;
    }

    std::vector<int> postOrder(){
        std::vector<int> result;
        postorder(root, result);
        return result;
    }

    std::vector<int> levelOrder(){
        std::vector<int> result;
        if(root == nullptr){
            return result;
        }

        std::queue<Node*> q;

        q.push(root);
        while(!q.empty()){
          Node* current = q.front();
          q.pop();
          result.push_back(current->id); 
          for(Node* child: current->children){
            q.push(child);
          }  
        }
        return result;
    }

    bool contains(int id){
        Node* found = findNode(root, id);
        if(found == nullptr){
            return false;
        }
        return true;
    }

    std::string getName(int id){
        Node* found = findNode(root, id);
        if(found == nullptr){
            return "";
        }
        return found->name;
    }

    std::string getType(int id){
        Node* found = findNode(root, id);
        if(found == nullptr){
            return "";
        }
        return found->type;
    }

    std::vector<int> getChildren(int id){
        std::vector<int> result;
        Node* found = findNode(root, id);
        if(found == nullptr){
            return result;
        }
        for(Node* child : found->children){
            result.push_back(child->id);
        }
        return result;
    }

};

#endif