
#include <iostream>
#include <cassert>
#include <cstdlib>
#include <filesystem>
#include <vector>

#include "server/hazard/hazard_history.h"

EventRec addEvent(EventLog& log, int type, uint32_t actorId, uint32_t targetId, int64_t time){
    EventRec event{};
    event.evType = type;
    event.actorId = actorId;
    event.targetId = targetId;

    assert(log.append(event, time) != 0);

    return event;
}

int main(){
    char path[] = "/tmp/aegis-history-XXXXXX";
    char* directory = mkdtemp(path);
    assert(directory != nullptr);

    std::string logPath = std::string(directory) + "/events.log";
    std::string err;

    {
        EventLog log;
        assert(log.open(logPath, err));

        HazardHistory history;

        assert(history.sync(log, err));
        assert(history.getLastProcessedSeq() == 0);
        assert(history.getHazardHistory(1) == nullptr);
        assert(history.getUserHistory(1) == nullptr);
        std::cout << "PASS: Empty history\n";

        addEvent(log, EV_SIGNUP, 1, 1, 100);
        assert(history.sync(log, err));
        assert(history.getLastProcessedSeq() == 1);
        assert(history.getHazardHistory(1) == nullptr);
        std::cout << "PASS: Non-hazard events ignored\n";

        addEvent(log, EV_REPORT, 1, 1, 200);
        assert(history.sync(log, err));

        assert(history.getHazardHistory(1)->size() == 1);
        assert(history.getUserHistory(1)->size() == 1);
        std::cout << "PASS: Report added to both histories\n";

        addEvent(log, EV_REPORT, 2, 2, 300);
        addEvent(log, EV_REPORT, 1, 3, 400);
        assert(history.sync(log, err));

        assert(history.getHazardHistory(2)->size() == 1);
        assert(history.getHazardHistory(3)->size() == 1);
        assert(history.getUserHistory(1)->size() == 2);
        assert(history.getUserHistory(2)->size() == 1);
        std::cout << "PASS: Separate hazard and user histories\n";

        addEvent(log, EV_CONFIRM, 2, 1, 500);
        assert(history.sync(log, err));

        assert(history.getHazardHistory(1)->size() == 2);
        assert(history.getUserHistory(2)->size() == 2);
        std::cout << "PASS: Confirmation stored in both histories\n";

        assert(history.hasVoted(1, 2, EV_CONFIRM));
        std::cout << "PASS: Previous confirmation detected\n";

        assert(!history.hasVoted(1, 3, EV_CONFIRM));
        std::cout << "PASS: Different user can confirm\n";

        assert(!history.hasVoted(2, 2, EV_CONFIRM));
        std::cout << "PASS: Votes isolated by hazard ID\n";

        assert(!history.hasVoted(1, 2, EV_FIXED_VOTE));
        std::cout << "PASS: Different vote types are independent\n";

        addEvent(log, EV_FIXED_VOTE, 2, 1, 600);
        assert(history.sync(log, err));

        assert(history.hasVoted(1, 2, EV_FIXED_VOTE));
        assert(history.getUserHistory(2)->size() == 3);
        std::cout << "PASS: Previous fixed vote detected and stored in user history\n";

        addEvent(log, EV_EXPIRED, 0, 1, 700);
        addEvent(log, EV_UNDO, 1, 3, 800);
        addEvent(log, EV_REMOVED, 4, 2, 900);
        addEvent(log, EV_RESTORE, 4, 2, 1000);

        assert(history.sync(log, err));

        assert(history.getHazardHistory(1)->size() == 4);
        assert(history.getHazardHistory(2)->size() == 3);
        assert(history.getHazardHistory(3)->size() == 2);
        std::cout << "PASS: Lifecycle events recorded\n";

        assert(history.getUserHistory(1)->size() == 2);
        assert(history.getUserHistory(2)->size() == 3);
        assert(history.getUserHistory(4) == nullptr);
        std::cout << "PASS: User history contains reports and votes only\n";

        const auto* hazard = history.getHazardHistory(1);

        std::vector<int> forward;

        for(const EventRec& event : *hazard){
            forward.push_back(event.evType);
        }

        std::vector<int> expectedForward = {
            EV_REPORT,
            EV_CONFIRM,
            EV_FIXED_VOTE,
            EV_EXPIRED
        };

        assert(forward == expectedForward);
        std::cout << "PASS: Oldest-first hazard traversal\n";

        std::vector<int> backward;

        for(auto it = hazard->rbegin(); it != hazard->rend(); it++){
            backward.push_back(it->evType);
        }

        std::vector<int> expectedBackward = {
            EV_EXPIRED,
            EV_FIXED_VOTE,
            EV_CONFIRM,
            EV_REPORT
        };

        assert(backward == expectedBackward);
        std::cout << "PASS: Newest-first hazard traversal\n";

        const auto* user = history.getUserHistory(1);

        std::vector<uint32_t> reports;

        for(auto it = user->rbegin(); it != user->rend(); it++){
            reports.push_back(it->targetId);
        }

        std::vector<uint32_t> expectedReports = {3, 1};

        assert(reports == expectedReports);
        std::cout << "PASS: Newest-first user reports\n";

        const auto* activity = history.getUserHistory(2);

        std::vector<int> userEvents;

        for(auto it = activity->rbegin(); it != activity->rend(); it++){
            userEvents.push_back(it->evType);
        }

        std::vector<int> expectedActivity = {
            EV_FIXED_VOTE,
            EV_CONFIRM,
            EV_REPORT
        };

        assert(userEvents == expectedActivity);
        std::cout << "PASS: Newest-first user activity traversal\n";

        assert(history.sync(log, err));
        assert(history.sync(log, err));

        assert(history.getHazardHistory(1)->size() == 4);
        assert(history.getUserHistory(1)->size() == 2);
        assert(history.getUserHistory(2)->size() == 3);
        assert(history.getLastProcessedSeq() == log.lastSeq());
        std::cout << "PASS: Repeated sync does not duplicate events\n";

        assert(history.getHazardHistory(999) == nullptr);
        assert(history.getUserHistory(999) == nullptr);
        assert(!history.hasVoted(999, 1, EV_CONFIRM));
        std::cout << "PASS: Unknown IDs handled safely\n";

        history.clear();

        assert(history.getLastProcessedSeq() == 0);
        assert(history.getHazardHistory(1) == nullptr);
        assert(history.getUserHistory(1) == nullptr);
        std::cout << "PASS: Clear history\n";

        assert(history.rebuild(log, err));
        assert(history.getHazardHistory(1)->size() == 4);
        assert(history.getUserHistory(1)->size() == 2);
        assert(history.getUserHistory(2)->size() == 3);
        assert(history.hasVoted(1, 2, EV_CONFIRM));
        std::cout << "PASS: Complete history rebuild\n";
    }

    {
        EventLog reopenedLog;
        assert(reopenedLog.open(logPath, err));

        HazardHistory restartedHistory;

        assert(restartedHistory.rebuild(reopenedLog, err));

        assert(restartedHistory.getHazardHistory(1)->size() == 4);
        assert(restartedHistory.getHazardHistory(2)->size() == 3);
        assert(restartedHistory.getUserHistory(1)->size() == 2);
        assert(restartedHistory.getUserHistory(2)->size() == 3);
        assert(restartedHistory.hasVoted(1, 2, EV_CONFIRM));
        assert(restartedHistory.hasVoted(1, 2, EV_FIXED_VOTE));

        std::cout << "PASS: History recovered after reopening event log\n";

        addEvent(reopenedLog, EV_CONFIG_CHANGED, 4, 0, 1100);

        assert(restartedHistory.sync(reopenedLog, err));
        assert(restartedHistory.getHazardHistory(1)->size() == 4);
        assert(restartedHistory.getLastProcessedSeq() == reopenedLog.lastSeq());

        std::cout << "PASS: Configuration events ignored\n";

        addEvent(reopenedLog, EV_REPORT, 3, 4, 1200);
        assert(restartedHistory.sync(reopenedLog, err));
        assert(restartedHistory.getHazardHistory(4)->size() == 1);
        assert(restartedHistory.getUserHistory(3)->size() == 1);
        std::cout << "PASS: New events after restart\n";
    }

    std::filesystem::remove_all(directory);
    std::cout << "\nAll hazard history tests passed!\n";
    return 0;
}
