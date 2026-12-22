#include <cassert>
#include <iostream>
#include <filesystem>
#include <chrono>
#include "server/hazard/hazard_integration.h"

int main(){
    std::string err;
    auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();

    std::string path = "/tmp/aegis_integration_" + std::to_string(stamp) + ".bin";

    {
        HazardStore store;
        assert(store.open(path, err));
        Settings settings;
        ConfigRec config = makeHazardConfig(settings);

        for(int i = 0; i < 16; i++){
            assert(config.slot[i] == settings.v[i]);
        }

        settings.v[CFG_EXPIRY_HOURS] = 72;
        config = makeHazardConfig(settings);

        assert(config.slot[CFG_EXPIRY_HOURS] == 72);
        std::cout << "PASS 1: Settings conversion\n";
        std::vector<HazardRec> active;
        assert(collectActiveHazards(store, active, err));
        assert(active.empty());
        std::cout << "PASS 2: Empty active collection\n";

        RedoRegistry redo;
        registerHazardRedo(redo, store);

        assert(redo.has(EV_REPORT));
        assert(redo.has(EV_CONFIRM));
        assert(redo.has(EV_FIXED_VOTE));
        assert(redo.has(EV_EXPIRED));
        assert(redo.has(EV_UNDO));
        assert(redo.has(EV_REMOVED));
        assert(redo.has(EV_RESTORE));
        assert(!redo.has(EV_SIGNUP));

        std::cout << "PASS 3: Redo registration\n";

        EventRec report{

        };
        report.seq = 1;
        report.evType = EV_REPORT;
        report.actorId = 1;
        report.targetId = 1;
        report.x = 2;
        report.y = 3;
        report.hazType = POTHOLE;
        report.severity = 3;
        report.time = 1000;
        report.valueB = 5000;

        assert(redo.apply(report));
        assert(store.count() == 1);

        HazardRec hazard{};

        assert(store.get(1, hazard));
        assert(hazard.status == HAZARD_ACTIVE);
        assert(hazard.lastSeq == 1);

        std::cout << "PASS 4: Recover missing report\n";

        assert(redo.apply(report));
        assert(store.count() == 1);

        std::cout << "PASS 5: Duplicate replay prevention\n";

        EventRec confirm{};

        confirm.seq = 2;
        confirm.evType = EV_CONFIRM;
        confirm.actorId = 2;
        confirm.targetId = 1;
        confirm.time = 1100;
        confirm.valueA = 1;
        confirm.valueB = 6000;

        assert(redo.apply(confirm));
        assert(store.get(1, hazard));
        assert(hazard.confirms == 1);
        assert(hazard.expiresAt == 6000);
        assert(hazard.lastSeq == 2);

        std::cout << "PASS 6: Recover confirmation\n";

        assert(redo.apply(confirm));
        assert(store.get(1, hazard));
        assert(hazard.confirms == 1);

        std::cout << "PASS 7: Confirmation replay prevention\n";

        assert(collectActiveHazards(store, active, err));
        assert(active.size() == 1);
        assert(active[0].id == 1);

        std::cout << "PASS 8: Active hazard collection\n";
        EventRec expired{};

        expired.seq = 3;
        expired.evType = EV_EXPIRED;
        expired.targetId = 1;
        expired.time = 6000;

        assert(redo.apply(expired));
        assert(store.get(1, hazard));
        assert(hazard.status == HAZARD_EXPIRED);

        assert(collectActiveHazards(store, active, err));
        assert(active.empty());

        std::cout << "PASS 9: Expiry and active filtering\n";

        assert(redo.apply(report));
        assert(store.get(1, hazard));
        assert(hazard.status == HAZARD_EXPIRED);
        assert(hazard.lastSeq == 3);

        std::cout << "PASS 10: Old event cannot overwrite new state\n";

        EventRec invalid = report;

        invalid.seq = 4;
        invalid.targetId = 5;

        assert(!redo.apply(invalid));
        assert(store.count() == 1);

        std::cout << "PASS 11: Invalid report ID rejected\n";
    }

    {
        HazardStore reopened;
        assert(reopened.open(path, err));
        HazardRec hazard{};
        assert(reopened.get(1, hazard));
        assert(hazard.status == HAZARD_EXPIRED);
        assert(hazard.confirms == 1);
        assert(hazard.lastSeq == 3);
        std::cout << "PASS 12: Binary persistence after reopening\n";
    }

    std::filesystem::remove(path);
    std::cout << "\nAll 12 integration tests passed!\n";

    return 0;
}