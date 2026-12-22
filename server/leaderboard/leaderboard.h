#ifndef LEADERBOARD_H
#define LEADERBOARD_H

#include <string>
#include <vector>
#include <cstring>
#include <cstdint>
#include <map>
#include "server/ds/avl.h"
#include "server/common/records.h"
#include "server/common/json.h"
#include "server/storage/fixed_file.h"
#include "server/auth/users.h"


class Leaderboard{
private:
    AVLTree tree;
    std::map<uint32_t, int> userReputations;


public:
    //build leaderboard from saved users
    bool rebuild(FixedFile<UserRec>& users, std::string& err){
        tree.clear();
        userReputations.clear();

        for(uint32_t i = 0; i < users.count(); i++){
            UserRec user{};

            if(!users.read(i, user)){
                tree.clear();
                userReputations.clear();
                err = "Failed to read user record.";
                return false;
            }

            if(user.id != i + 1){
                tree.clear();
                userReputations.clear();
                err = "Invalid user ID.";
                return false;
            }

            if(!addUser(user)){
                tree.clear();
                userReputations.clear();
                err = "Failed to insert user into leaderboard.";
                return false;
            }
        }

        err.clear();
        return true;
    }

    //build leaderboard using live user store
    bool rebuild(UserStore& users, std::string& err){
        tree.clear();
        userReputations.clear();

        for(uint32_t i = 0; i < users.count(); i++){
            UserRec user{};

            if(!users.get(i + 1, user) || user.id != i + 1 || !addUser(user)){
                tree.clear();
                userReputations.clear();
                err = "Failed to rebuild leaderboard.";
                return false;
            }
        }
        err.clear();
        return true;
    }




    //add new registered user
    bool addUser(const UserRec& user){
        if(user.id == 0 || userReputations.count(user.id) != 0){
            return false;
        }
        if(!tree.insert(user.id, user.reputation)){
            return false;
        }
        userReputations[user.id] = user.reputation;
        return true;
    }

    //replace old reputation with new reputation
    bool updateReputation(uint32_t id, int oldRep, int newRep){
        auto it = userReputations.find(id);
        if(it == userReputations.end() ||
            it->second != oldRep){
            return false;
        }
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
        it->second = newRep;
        return true;
    }

    //sync leaderboard with saved user records
    bool syncUsers(UserStore& users, std::string& err){
        for(uint32_t i = 0; i < users.count(); i++){
            UserRec user{};
            if(!users.get(i + 1, user) || user.id != i + 1){
                err = "Failed to read user.";
                return false;
            }

            auto it = userReputations.find(user.id);

            //new registered user
            if(it == userReputations.end()){
                if(!addUser(user)){
                    err = "Failed to add user.";
                    return false;
                }
            }

            //existing user with changed reputation
            else if(it->second != user.reputation){
                if(!updateReputation(user.id, it->second, user.reputation)){
                    err = "Failed to update reputation.";
                    return false;
                }
            }
        }
        err.clear();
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


    //prepare leaderboard response using live user store
    std::string buildResponse(
        UserStore& users, size_t limit = 10) const{
        std::vector<uint32_t> ids = tree.topUsers(limit);
        std::string result = "[";

        for(size_t i = 0; i < ids.size(); i++){
            UserRec user{};

            if(!users.get(ids[i], user) || user.id != ids[i]){
                return errorJson("STORAGE_ERROR", "Invalid user record.");
            }

            if(std::memchr(user.username, '\0',
                sizeof(user.username)) == nullptr){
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

        result += item.finish();
    }

    result += "]";

    JsonWriter response;
    response.boolean("ok", true);
    response.raw("leaderboard", result);

    return response.finish();
}
};

#endif