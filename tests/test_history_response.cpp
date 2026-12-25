
#include <iostream>
#include <cassert>
#include <filesystem>
#include <cstdlib>
#include "server/hazard/history_response.h"
#include "server/hazard/hazard_service.h"

using namespace std;

int main(){
    Grid grid;
    string err;

    assert(grid.load("data/map.bin", err));

    ConfigRec config{};
    config.slot[CFG_MAX_SEVERITY] = 5;
    config.slot[CFG_MIN_CONFIRMS] = 2;
    config.slot[CFG_EXPIRY_HOURS] = 24;
    config.slot[CFG_NIGHT_MULT] = 20;
    config.slot[CFG_NIGHT_START] = 20;
    config.slot[CFG_NIGHT_END] = 6;
    config.slot[CFG_UTC_OFFSET] = 5;

    int64_t now = 36000;
    MapVersion version(now);

    char path[] = "/tmp/aegis-history-response-XXXXXX";
    char* directory = mkdtemp(path);

    assert(directory != nullptr);

    string folder = directory;

    {
        HazardStore store;
        EventLog log;
        HazardHistory history;

        assert(store.open(folder + "/hazards.bin", err));
        assert(log.open(folder + "/events.log", err));
        assert(history.rebuild(log, err));

        string response;
        EventRec event{};
        HazardRec hazard{};

        response = buildUserHistoryResponse(1, history, store, config, false);

        assert(response.find("\"ok\":true") != string::npos);
        assert(response.find("\"reportCount\":0") != string::npos);
        assert(response.find("\"voteCount\":0") != string::npos);
        assert(response.find("\"reports\":[]") != string::npos);
        assert(response.find("\"votes\":[]") != string::npos);

        cout << "Test 1 passed: Empty user history\n";

        assert(buildHistoryArray(nullptr, true) == "[]");
        assert(buildHistoryArray(nullptr, false) == "[]");

        cout << "Test 2 passed: Empty history array\n";

        assert(prepareReportEvent(grid, store, log, config, 1, 2, 3, POTHOLE, 4, now, event, err));
        assert(saveReportEvent(event, log, store, grid, config, version, err));
        assert(history.sync(log, err));
        assert(store.get(1, hazard));

        response = buildHazardDetailsResponse(hazard, history, config, false, 1);

        assert(response.find("\"ok\":true") != string::npos);
        assert(response.find("\"count\":1") != string::npos);
        assert(response.find("\"event\":\"Reported\"") != string::npos);
        assert(response.find("\"hazardId\":1") != string::npos);

        cout << "Test 3 passed: Hazard details with report history\n";

        assert(response.find("\"ownReport\":true") != string::npos);
        assert(response.find("\"alreadyConfirmed\":false") != string::npos);
        assert(response.find("\"alreadyFixed\":false") != string::npos);

        cout << "Test 4 passed: Reporter flags\n";

        response = buildHazardDetailsResponse(hazard, history, config, false, 2);

        assert(response.find("\"ownReport\":false") != string::npos);
        assert(response.find("\"alreadyConfirmed\":false") != string::npos);
        assert(response.find("\"alreadyFixed\":false") != string::npos);

        cout << "Test 5 passed: Other user flags\n";

        response = buildUserHistoryResponse(1, history, store, config, false);

        assert(response.find("\"reportCount\":1") != string::npos);
        assert(response.find("\"voteCount\":0") != string::npos);
        assert(response.find("\"event\":\"Reported\"") != string::npos);

        cout << "Test 6 passed: User report response\n";

        assert(prepareConfirmEvent(store, log, config, 1, 2, now + 60, event, err, &history));
        assert(saveVoteEvent(event, log, store, grid, config, version, err, &history));
        assert(history.sync(log, err));
        assert(store.get(1, hazard));

        response = buildHazardDetailsResponse(hazard, history, config, false, 2);

        assert(response.find("\"count\":2") != string::npos);
        assert(response.find("\"alreadyConfirmed\":true") != string::npos);
        assert(response.find("\"alreadyFixed\":false") != string::npos);

        cout << "Test 7 passed: Confirmation flags updated\n";

        response = buildUserHistoryResponse(2, history, store, config, false);

        assert(response.find("\"reportCount\":0") != string::npos);
        assert(response.find("\"voteCount\":1") != string::npos);
        assert(response.find("\"event\":\"Still There\"") != string::npos);
        assert(response.find("\"reports\":[]") != string::npos);

        cout << "Test 8 passed: Confirmation in user vote history\n";

        assert(prepareFixedVoteEvent(store, log, config, 1, 2, now + 120, event, err, &history));
        assert(saveVoteEvent(event, log, store, grid, config, version, err, &history));
        assert(history.sync(log, err));
        assert(store.get(1, hazard));

        response = buildHazardDetailsResponse(hazard, history, config, false, 2);

        assert(response.find("\"count\":3") != string::npos);
        assert(response.find("\"alreadyConfirmed\":true") != string::npos);
        assert(response.find("\"alreadyFixed\":true") != string::npos);

        cout << "Test 9 passed: Independent vote flags\n";

        response = buildHazardDetailsResponse(hazard, history, config, false, 2, true);

        assert(response.find("\"event\":\"Fixed Vote\"") != string::npos);
        assert(response.find("\"event\":\"Still There\"") != string::npos);
        assert(response.find("\"event\":\"Reported\"") != string::npos);
        assert(response.find("\"event\":\"Fixed Vote\"") < response.find("\"event\":\"Still There\""));
        assert(response.find("\"event\":\"Still There\"") < response.find("\"event\":\"Reported\""));

        cout << "Test 10 passed: Newest-first hazard history\n";

        response = buildHazardDetailsResponse(hazard, history, config, false, 2, false);

        assert(response.find("\"event\":\"Reported\"") != string::npos);
        assert(response.find("\"event\":\"Still There\"") != string::npos);
        assert(response.find("\"event\":\"Fixed Vote\"") != string::npos);
        assert(response.find("\"event\":\"Reported\"") < response.find("\"event\":\"Still There\""));
        assert(response.find("\"event\":\"Still There\"") < response.find("\"event\":\"Fixed Vote\""));

        cout << "Test 11 passed: Oldest-first hazard history\n";

        response = buildUserHistoryResponse(2, history, store, config, false, true);

        assert(response.find("\"voteCount\":2") != string::npos);
        assert(response.find("\"event\":\"Fixed Vote\"") != string::npos);
        assert(response.find("\"event\":\"Still There\"") != string::npos);
        assert(response.find("\"event\":\"Fixed Vote\"") < response.find("\"event\":\"Still There\""));

        cout << "Test 12 passed: Newest-first user votes\n";

        response = buildUserHistoryResponse(2, history, store, config, false, false);

        assert(response.find("\"event\":\"Still There\"") != string::npos);
        assert(response.find("\"event\":\"Fixed Vote\"") != string::npos);
        assert(response.find("\"event\":\"Still There\"") < response.find("\"event\":\"Fixed Vote\""));

        cout << "Test 13 passed: Oldest-first user votes\n";

        assert(prepareReportEvent(grid, store, log, config, 1, 2, 4, FLOODING, 3, now + 180, event, err));
        assert(saveReportEvent(event, log, store, grid, config, version, err));
        assert(history.sync(log, err));

        response = buildUserHistoryResponse(1, history, store, config, false, true);

        assert(response.find("\"reportCount\":2") != string::npos);
        assert(response.find("\"voteCount\":0") != string::npos);
        assert(response.find("\"hazardId\":2") != string::npos);
        assert(response.find("\"hazardId\":1") != string::npos);
        assert(response.find("\"hazardId\":2") < response.find("\"hazardId\":1"));

        cout << "Test 14 passed: Multiple reports in newest-first order\n";

        response = buildUserHistoryResponse(1, history, store, config, false, false);

        assert(response.find("\"hazardId\":1") != string::npos);
        assert(response.find("\"hazardId\":2") != string::npos);
        assert(response.find("\"hazardId\":1") < response.find("\"hazardId\":2"));

        cout << "Test 15 passed: Multiple reports in oldest-first order\n";

        response = buildUserHistoryResponse(2, history, store, config, false);

        assert(response.find("\"reportCount\":0") != string::npos);
        assert(response.find("\"voteCount\":2") != string::npos);
        assert(response.find("\"hazardId\":2") == string::npos);

        cout << "Test 16 passed: User histories remain independent\n";

        assert(prepareFixedVoteEvent(store, log, config, 1, 3, now + 240, event, err, &history));
        assert(saveVoteEvent(event, log, store, grid, config, version, err, &history));
        assert(history.sync(log, err));
        assert(store.get(1, hazard));

        assert(hazard.status == HAZARD_FIXED);

        response = buildHazardDetailsResponse(hazard, history, config, false, 3);

        assert(response.find("\"ok\":true") != string::npos);
        assert(response.find("\"count\":4") != string::npos);
        assert(response.find("\"event\":\"Resolved\"") != string::npos);
        assert(response.find("\"resolvedAt\":36240") != string::npos);

        cout << "Test 17 passed: Resolved hazard history available\n";

        response = buildUserHistoryResponse(3, history, store, config, false);

        assert(response.find("\"reportCount\":0") != string::npos);
        assert(response.find("\"voteCount\":1") != string::npos);
        assert(response.find("\"event\":\"Resolved\"") != string::npos);

        cout << "Test 18 passed: Resolving vote in user history\n";

        response = buildUserHistoryResponse(1, history, store, config, false);

        assert(response.find("\"reportCount\":2") != string::npos);
        assert(response.find("\"hazardId\":1") != string::npos);

        cout << "Test 19 passed: Resolved hazard remains in report history\n";

        assert(prepareReportEvent(grid, store, log, config, 2, 7, 3, ACCIDENT, 4, now + 300, event, err));
        assert(saveReportEvent(event, log, store, grid, config, version, err));
        assert(history.sync(log, err));

        response = buildUserHistoryResponse(2, history, store, config, false);

        assert(response.find("\"reportCount\":1") != string::npos);
        assert(response.find("\"voteCount\":2") != string::npos);
        assert(response.find("\"hazardId\":3") != string::npos);

        cout << "Test 20 passed: Reports and votes returned together\n";

        HazardRec unknown{};
        unknown.id = 999;

        response = buildHazardDetailsResponse(unknown, history, config, false, 1);

        assert(response.find("\"ok\":false") != string::npos);
        assert(response.find("HISTORY_ERROR") != string::npos);

        cout << "Test 21 passed: Missing hazard history rejected\n";

        assert(getHistoryEventName(EV_EXPIRED) == "Expired");
        assert(getHistoryEventName(EV_UNDO) == "Undone");
        assert(getHistoryEventName(EV_REMOVED) == "Removed");
        assert(getHistoryEventName(EV_RESTORE) == "Restored");
        assert(getHistoryEventName(999) == "Unknown");

        cout << "Test 22 passed: Lifecycle event names\n";

        HazardHistory rebuiltHistory;

        assert(rebuiltHistory.rebuild(log, err));

        string originalResponse = buildUserHistoryResponse(2, history, store, config, false);
        string rebuiltResponse = buildUserHistoryResponse(2, rebuiltHistory, store, config, false);

        assert(originalResponse == rebuiltResponse);

        cout << "Test 23 passed: Rebuilt history produces identical response\n";

        EventRec invalidEvent{};
        invalidEvent.evType = EV_REPORT;
        invalidEvent.actorId = 9;
        invalidEvent.targetId = 999;

        assert(log.append(invalidEvent, now + 360) != 0);
        assert(history.sync(log, err));

        response = buildUserHistoryResponse(9, history, store, config, false);

        assert(response.find("\"ok\":false") != string::npos);
        assert(response.find("HISTORY_ERROR") != string::npos);
        cout << "Test 24 passed: Invalid storage reference rejected\n";
    }

    filesystem::remove_all(folder);
    cout << "\nAll 24 history response tests passed!\n";
    return 0;
}
