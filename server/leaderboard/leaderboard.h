#ifndef LEADERBOARD_H
#define LEADERBOARD_H

#include <string>
#include <vector>
#include <cstring>
#include <cstdint>
#include "server/ds/avl.h"
#include "server/common/records.h"
#include "server/common/json.h"
#include "server/storage/fixed_file.h"

class Leaderboard{
private:
    AVLTree tree;

public:
    //build leaderboard from saved users
    bool rebuild(FixedFile<UserRec>& users, std::string& err){
        tree.clear();
        for(uint32_t i = 0; i < users.count(); i++){
            UserRec user{

            };
            if(!users.read(i, user)){
                tree.clear();
                err = "Failed to read user record.";
                return false;
            }
            if(user.id != i + 1){
                tree.clear();
                err = "Invalid user ID.";
                return false;
            }
            if(!tree.insert(user.id, user.reputation)){
                tree.clear();
                err = "Failed to insert user into leaderboard.";
                return false;
            }
        }
        err.clear();
        return true;
    }

    //add new registered user
    bool addUser(const UserRec& user){
        return tree.insert(user.id, user.reputation);
    }

    //replace old reputation with new reputation
    bool updateReputation(uint32_t id, int oldRep, int newRep){
        if(!tree.contains(id, oldRep)){
            return false;
        }
        if(oldRep == newRep){
            return true;
        }
        if(tree.contains(id, newRep)){
            return false;
        }
        if(!tree.insert(id, newRep)){
            return false;
        }
        if(!tree.remove(id, oldRep)){
            tree.remove(id, newRep);
            return false;
        }
        return true;
    }

    // return ids of top reputation users
    std::vector<uint32_t> topUsers(size_t limit = 10) const{
        return tree.topUsers(limit);
    }
    bool empty() const{
        return tree.empty();
    }
    bool isBalanced() const{
        return tree.isBalanced();
    }

    //prepare leaderboard response for frontend
    std::string buildResponse(FixedFile<UserRec>& users, size_t limit = 10) const{
        std::vector<uint32_t> ids = tree.topUsers(limit);
        std::string result = "[";
        for(size_t i = 0; i < ids.size(); i++){
            UserRec user{

            };

            //binary file sa user record read krna
            if(!users.read(ids[i] - 1, user)){
                return errorJson("STORAGE_ERROR", "Failed to read user.");
            }
            if(user.id != ids[i]){
                return errorJson("STORAGE_ERROR", "Invalid user record.");
            }
            if(std::memchr(user.username, '\0', sizeof(user.username)) == nullptr){
                return errorJson("STORAGE_ERROR", "Invalid username.");
            }
            if(!tree.contains(user.id, user.reputation)){
                return errorJson("LEADERBOARD_ERROR", "Reputation mismatch.");
            }

            JsonWriter item;
            item.num("rank", i + 1);
            item.num("userId", user.id);
            item.str("username", user.username);
            item.num("reputation", user.reputation);

            if(i > 0){
                result += ",";
            }
            result = result + item.finish();
        }
        result += "]";
        JsonWriter response;
        response.boolean("ok", true);
        response.raw("leaderboard", result);

        return response.finish();
    }
};

#endif