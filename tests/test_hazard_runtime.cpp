#include <cassert>
#include <iostream>
#include <filesystem>
#include <chrono>

#include "server/hazard/hazard_runtime.h"

int main(){
    std::string err;

    auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();

    std::string dir = "/tmp/aegis_runtime_" + std::to_string(stamp);
    std::filesystem::create_directories(dir);
    std::filesystem::copy_file("data/map.bin", dir + "/map.bin");
    std::filesystem::copy_file("data/places.bin", dir + "/places.bin");

    {
        int64_t now = 100000;
        Settings settings;
        HazardRuntime runtime(now);

        assert(runtime.open(dir, err));
        assert(runtime.grid.getWidth() == 20);
        assert(runtime.grid.getHeight() == 20);
        assert(runtime.places.size() == 45);

        std::cout << "PASS 1: Runtime files loaded\n";

        assert(runtime.rebuild(settings, now, err));
        assert(runtime.totalHazards() == 0);
        assert(runtime.expiryManager.empty());

        std::cout << "PASS 2: Empty runtime rebuild\n";

        uint32_t count = 0;

        assert(runtime.activeHazardCount(count, err));
        assert(count == 0);

        std::cout << "PASS 3: Empty hazard statistics\n";

        EventRec report{};
        report.seq = 1;
        report.evType = EV_REPORT;
        report.actorId = 1;
        report.targetId = 1;
        report.x = 2;
        report.y = 3;
        report.hazType = POTHOLE;
        report.severity = 4;
        report.time = now;
        report.valueB = now + 3600;

        assert(redoHazardEvent(runtime.store, report));
        assert(runtime.rebuild(settings, now, err));
        assert(runtime.grid.getActiveHazard(2, 3, POTHOLE) == 1);

        std::cout << "PASS 4: Grid rebuilt from hazard storage\n";
        assert(runtime.bloom.maybe(hazardKey(2, 3, POTHOLE)));

        std::cout << "PASS 5: Bloom rebuilt from active hazards\n";

        assert(runtime.expiryManager.size() == 1);

        std::cout << "PASS 6: Expiry heap rebuilt\n";

        assert(runtime.totalHazards() == 1);
        assert(runtime.activeHazardCount(count, err));
        assert(count == 1);

        std::cout << "PASS 7: Hazard statistics\n";

        settings.v[CFG_NIGHT_START] = 0;
        settings.v[CFG_NIGHT_END] = 23;
        settings.v[CFG_UTC_OFFSET] = 0;
        settings.v[CFG_NIGHT_MULT] = 10;

        assert(runtime.refreshRisk(settings, now, err));
        assert(runtime.night);
        assert(runtime.grid.getRisk(2, 3) == 2);
        std::cout << "PASS 8: Initial risk calculation\n";
        int64_t oldVersion = runtime.mapVersion.getVersion();
        settings.v[CFG_NIGHT_MULT] = 20;

        assert(runtime.refreshRisk(settings, now, err));
        assert(runtime.grid.getRisk(2, 3) == 4);
        assert(runtime.mapVersion.getVersion() == oldVersion + 1);

        std::cout << "PASS 9: Settings change updates risk and version\n";

        EventRec expired{};
        expired.seq = 2;
        expired.evType = EV_EXPIRED;
        expired.targetId = 1;
        expired.time = report.valueB;

        assert(redoHazardEvent(runtime.store, expired));
        assert(runtime.rebuild(settings, expired.time, err));

        assert(runtime.totalHazards() == 1);
        assert(runtime.activeHazardCount(count, err));
        assert(count == 0);

        std::cout << "PASS 10: Historical and active counts\n";
        assert(runtime.grid.getActiveHazard(2, 3, POTHOLE) == 0);
        assert(runtime.grid.getRisk(2, 3) == 0);
        std::cout << "PASS 11: Expired hazard removed from grid\n";
        assert(!runtime.bloom.maybe(hazardKey(2, 3, POTHOLE)));

        assert(runtime.expiryManager.empty());
        std::cout << "PASS 12: Bloom and heap rebuilt correctly\n";
    }

    {
        HazardRuntime reopened(200000);
        Settings settings;
        assert(reopened.open(dir, err));
        assert(reopened.rebuild(settings, 200000, err));

        uint32_t count = 0;

        assert(reopened.totalHazards() == 1);
        assert(reopened.activeHazardCount(count, err));
        assert(count == 0);
        std::cout << "PASS 13: Runtime persistence after restart\n";
    }
    std::filesystem::remove_all(dir);
    std::cout << "\nAll 13 runtime tests passed!\n";

    return 0;
}