#include <iostream>
#include <cassert>
#include <cstring>
#include <filesystem>
#include <cstdlib>
#include "server/leaderboard/leaderboard.h"

using namespace std;
UserRec makeUser(uint32_t id, const string& name, int reputation){
    UserRec user{

    };
    user.id = id;
    user.reputation = reputation;
    user.status = 1;
    strncpy(user.username, name.c_str(), sizeof(user.username) - 1);
    return user;
}

int main(){
    char tempDir[] = "/tmp/aegis_leaderboard_XXXXXX";
    assert(mkdtemp(tempDir) != nullptr);
    string path = string(tempDir) + "/users.bin";
    string err;
    {
        FixedFile<UserRec> users;
        assert(users.open(path, err));

        Leaderboard leaderboard;

        assert(leaderboard.empty());
        assert(leaderboard.topUsers().empty());
        cout << "Test 1: Empty leaderboard passed\n";

        assert(leaderboard.rebuild(users, err));
        assert(leaderboard.empty());
        cout << "Test 2: Empty file rebuild passed\n";

        UserRec u1 = makeUser(1, "maham", 10);
        UserRec u2 = makeUser(2, "zara", 20);
        UserRec u3 = makeUser(3, "ali", 15);
        UserRec u4 = makeUser(4, "ahmed", 20);

        assert(users.append(u1));
        assert(users.append(u2));
        assert(users.append(u3));
        assert(users.append(u4));

        assert(leaderboard.rebuild(users, err));
        assert(!leaderboard.empty());
        assert(leaderboard.isBalanced());
        cout << "Test 3: Rebuild from binary file passed\n";

        assert(leaderboard.topUsers() == vector<uint32_t>({2, 4, 3, 1}));
        cout << "Test 4: Reputation ranking passed\n";

        assert(leaderboard.topUsers(2) == vector<uint32_t>({2, 4}));
        cout << "Test 5: Equal reputation ordering passed\n";

        assert(leaderboard.topUsers(1) == vector<uint32_t>({2}));
        assert(leaderboard.topUsers(0).empty());
        assert(leaderboard.topUsers(100).size() == 4);
        cout << "Test 6: Leaderboard limits passed\n";

        UserRec u5 = makeUser(5, "sara", 30);
        assert(users.append(u5));
        assert(leaderboard.addUser(u5));
        assert(leaderboard.topUsers(1)[0] == 5);
        cout << "Test 7: New user insertion passed\n";

        assert(!leaderboard.addUser(u5));
        cout << "Test 8: Duplicate entry rejection passed\n";
        UserRec duplicate = u5;
        duplicate.reputation = 99;
        assert(!leaderboard.addUser(duplicate));
        assert(leaderboard.topUsers().size() == 5);
        assert(leaderboard.topUsers(1)[0] == 5);
        UserRec invalidUser = makeUser(0, "invalid", 100);
        assert(!leaderboard.addUser(invalidUser));

        cout << "Test 8B: Duplicate ID and invalid ID rejected\n";

        u1.reputation = 40;
        assert(users.write(0, u1));
        assert(leaderboard.updateReputation(1, 10, 40));
        assert(leaderboard.topUsers(1)[0] == 1);
        assert(leaderboard.isBalanced());
        cout << "Test 9: Reputation increase passed\n";

        u1.reputation = 5;
        assert(users.write(0, u1));
        assert(leaderboard.updateReputation(1, 40, 5));
        assert(leaderboard.topUsers().back() == 1);
        cout << "Test 10: Reputation decrease passed\n";

        assert(leaderboard.updateReputation(1, 5, 5));
        assert(leaderboard.topUsers().size() == 5);
        cout << "Test 11: Unchanged reputation passed\n";

        assert(!leaderboard.updateReputation(99, 0, 10));
        assert(!leaderboard.updateReputation(1, 100, 50));
        cout << "Test 12: Invalid reputation update passed\n";

        string response = leaderboard.buildResponse(users);

        assert(response.find("\"ok\":true") != string::npos);
        assert(response.find("\"leaderboard\":[") != string::npos);
        assert(response.find("\"username\":\"sara\"") != string::npos);
        assert(response.find("\"reputation\":30") != string::npos);
        assert(response.find("\"rank\":1") != string::npos);

        cout << "Test 13: JSON response passed\n";

        assert(response.find("\"salt\"") == string::npos);
        assert(response.find("\"hash\"") == string::npos);
        assert(response.find("\"token\"") == string::npos);
        cout << "Test 14: Sensitive data protection passed\n";

        response = leaderboard.buildResponse(users, 0);
        assert(response.find("\"leaderboard\":[]") != string::npos);
        cout << "Test 15: Empty JSON response passed\n";

        u1.reputation = 100;
        assert(users.write(0, u1));

        response = leaderboard.buildResponse(users);
        assert(response.find("LEADERBOARD_ERROR") != string::npos);
        cout << "Test 16: Reputation mismatch detection passed\n";

        assert(leaderboard.rebuild(users, err));
        assert(leaderboard.topUsers(1)[0] == 1);
        cout << "Test 17: Rebuild after reputation change passed\n";
    }

    {
        FixedFile<UserRec> users;
        assert(users.open(path, err));
        Leaderboard leaderboard;
        assert(leaderboard.rebuild(users, err));
        assert(leaderboard.topUsers() == vector<uint32_t>({1, 5, 2, 4, 3}));

        assert(leaderboard.isBalanced());
        cout << "Test 18: Persistence after reopening passed\n";
    }

    filesystem::remove_all(tempDir);

    cout << "\nAll 19 leaderboard tests passed!\n";

    return 0;
}