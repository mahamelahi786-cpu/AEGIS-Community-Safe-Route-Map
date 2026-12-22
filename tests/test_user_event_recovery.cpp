#include <cassert>
#include <iostream>
#include <filesystem>
#include <chrono>
#include "server/hazard/user_event_recovery.h"

int main(){
    std::string err;
    auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    std::string dir = "/tmp/aegis_user_recovery_" + std::to_string(stamp);
    std::filesystem::create_directories(dir);

    EventRec event{};
    {
        UserStore users;
        assert(users.open(dir + "/users.bin", err));
        UserRec user{};
        UserStore::setName(user, "testuser");

        user.lastSeq = 1;
        user.windowStart = 100000;
        user.windowCount = 1;

        assert(users.add(user));
        assert(user.id == 1);

        std::cout << "PASS 1: User storage initialized\n";

        event.evType = EV_REPORT;
        event.actorId = user.id;
        event.targetId = 1;
        event.seq = 2;

        user.windowCount = 2;
        assert(saveReportQuotaPayload(event, user));
        assert(event.valueA == 2);

        std::cout << "PASS 2: Report quota payload\n";
        assert(redoReportQuota(users, event));

        UserRec recovered{};

        assert(users.get(1, recovered));
        assert(recovered.windowCount == 2);
        assert(recovered.windowStart == 100000);
        assert(recovered.lastSeq == 2);

        std::cout << "PASS 3: Report quota recovery\n";

        assert(redoReportQuota(users, event));
        assert(users.get(1, recovered));
        assert(recovered.windowCount == 2);

        std::cout << "PASS 4: Duplicate replay protection\n";
        recovered.windowStart = 200000;
        recovered.windowCount = 1;

        event.seq = 3;
        assert(saveReportQuotaPayload(event, recovered));
        assert(redoReportQuota(users, event));
        assert(users.get(1, recovered));
        assert(recovered.windowStart == 200000);
        assert(recovered.windowCount == 1);

        std::cout << "PASS 5: New quota window recovery\n";

        recovered.windowStart = 7000000000LL;
        recovered.windowCount = 3;

        event.seq = 4;

        assert(saveReportQuotaPayload(event, recovered));
        assert(redoReportQuota(users, event));

        assert(users.get(1, recovered));
        assert(recovered.windowStart == 7000000000LL);
        assert(recovered.windowCount == 3);

        std::cout << "PASS 6: Full 64-bit timestamp recovery\n";

        EventRec older = event;
        older.seq = 2;
        older.valueA = 5;

        assert(redoReportQuota(users, older));
        assert(users.get(1, recovered));
        assert(recovered.windowCount == 3);
        assert(recovered.lastSeq == 4);

        std::cout << "PASS 7: Older event protection\n";

        EventRec invalid = event;
        invalid.seq = 5;
        invalid.valueA = -1;

        assert(!redoReportQuota(users, invalid));
        std::cout << "PASS 8: Invalid payload rejection\n";

        invalid = event;
        invalid.seq = 5;
        invalid.actorId = 99;

        assert(!redoReportQuota(users, invalid));
        std::cout << "PASS 9: Unknown user rejection\n";
    }

    {
        UserStore reopened;
        assert(reopened.open(dir + "/users.bin", err));

        UserRec user{};

        assert(reopened.get(1, user));
        assert(user.windowCount == 3);
        assert(user.windowStart == 7000000000LL);
        assert(user.lastSeq == 4);

        assert(redoReportQuota(reopened, event));

        assert(reopened.get(1, user));
        assert(user.windowCount == 3);
        std::cout << "PASS 10: Persistence after restart\n";
    }


    {
        UserStore users;
        HazardStore hazards;

        assert(users.open(dir + "/users.bin", err));
        assert(hazards.open(dir + "/hazards.bin", err));

        UserRec reporter{};
        assert(users.get(1, reporter));

        HazardRec hazard{};
        hazard.id = 1;
        hazard.reporterId = 1;
        hazard.x = 2;
        hazard.y = 3;
        hazard.type = 1;
        hazard.severity = 4;
        hazard.status = HAZARD_ACTIVE;
        hazard.createdAt = 100000;
        hazard.expiresAt = 300000;
        hazard.lastSeq = 5;

        assert(hazards.append(hazard));

        ConfigRec config{};
        config.slot[CFG_MIN_CONFIRMS] = 2;

        EventRec confirm{};
        confirm.evType = EV_CONFIRM;
        confirm.targetId = 1;
        confirm.actorId = 2;
        confirm.seq = 6;
        confirm.valueA = 1;

        assert(saveConfirmReputationPayload(confirm, hazard, reporter, config));
        assert(confirm.valueC == 1);
        assert(confirm.reserved1[0] == 1);

        assert(redoConfirmReputation(users, hazards, confirm));
        assert(users.get(1, reporter));
        assert(reporter.reputation == 1);

        std::cout << "PASS 11: First confirmation reputation\n";

        hazard.confirms = 1;
        confirm.actorId = 3;
        confirm.seq = 7;
        confirm.valueA = 2;

        assert(saveConfirmReputationPayload(confirm, hazard, reporter, config));

        assert(confirm.valueC == 4);
        assert(confirm.reserved1[0] == 3);

        assert(redoConfirmReputation(users, hazards, confirm));
        assert(users.get(1, reporter));
        assert(reporter.reputation == 4);

        std::cout << "PASS 12: Trust bonus reputation\n";

        EventRec olderConfirm = confirm;

        hazard.confirms = 2;
        hazard.flags = 1;

        confirm.actorId = 4;
        confirm.seq = 8;
        confirm.valueA = 3;

        assert(saveConfirmReputationPayload(confirm, hazard, reporter, config));

        assert(confirm.valueC == 5);
        assert(confirm.reserved1[0] == 1);

        assert(redoConfirmReputation(users, hazards, confirm));
        assert(users.get(1, reporter));
        assert(reporter.reputation == 5);

        std::cout << "PASS 13: Third confirmation reputation\n";

        EventRec invalid = confirm;
        invalid.actorId = reporter.id;

        assert(!saveConfirmReputationPayload(invalid, hazard, reporter, config));

        std::cout << "PASS 14: Own confirmation rejected\n";

        HazardRec custom = hazard;
        custom.flags = 0;
        custom.confirms = 2;

        config.slot[CFG_MIN_CONFIRMS] = 3;

        EventRec customConfirm = confirm;

        assert(saveConfirmReputationPayload(customConfirm, custom, reporter, config));

        assert(customConfirm.valueC == 8);
        assert(customConfirm.reserved1[0] == 3);

        std::cout << "PASS 15: Custom trust threshold\n";

        custom.flags = 1;

        assert(saveConfirmReputationPayload(customConfirm, custom, reporter, config));

        assert(customConfirm.valueC == 6);
        assert(customConfirm.reserved1[0] == 1);

        std::cout << "PASS 16: Trust bonus not awarded twice\n";

        assert(redoConfirmReputation(users, hazards, confirm));
        assert(users.get(1, reporter));
        assert(reporter.reputation == 5);

        std::cout << "PASS 17: Duplicate reputation replay\n";

        assert(redoConfirmReputation(users, hazards, olderConfirm));

        assert(users.get(1, reporter));
        assert(reporter.reputation == 5);
        assert(reporter.lastSeq == 8);

        std::cout << "PASS 18: Older reputation event protection\n";

        UserRec overflow = reporter;
        overflow.reputation = std::numeric_limits<int32_t>::max();

        assert(!saveConfirmReputationPayload(customConfirm, custom, overflow, config));

        std::cout << "PASS 19: Reputation overflow protection\n";
    }

    {
        UserStore reopened;
        assert(reopened.open(dir + "/users.bin", err));

        UserRec reporter{};

        assert(reopened.get(1, reporter));
        assert(reporter.reputation == 5);
        assert(reporter.lastSeq == 8);
        assert(reporter.windowCount == 3);
        assert(reporter.windowStart == 7000000000LL);

        std::cout << "PASS 20: Reputation and quota persistence\n";
    }

    std::filesystem::remove_all(dir);
    std::cout << "\nAll 20 user recovery tests passed!\n";

    return 0;
}