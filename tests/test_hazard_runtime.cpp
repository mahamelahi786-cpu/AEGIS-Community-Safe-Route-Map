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
        assert(runtime.undoManager.size(1) == 0);
        assert(runtime.recycleManager.empty());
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

        assert(runtime.expiryManager.size() == 1);
        std::cout << "PASS 5: Bloom rebuilt from active hazards\n";
        assert(runtime.expiryManager.size() == 1);
        assert(runtime.undoManager.size(1) == 1);
        assert(runtime.recycleManager.empty());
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
        assert(runtime.undoManager.size(1) == 0);
        assert(runtime.recycleManager.empty());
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

    std::string tickDir = dir + "_tick";
    std::filesystem::create_directories(tickDir);
    std::filesystem::copy_file("data/map.bin", tickDir + "/map.bin");
    std::filesystem::copy_file("data/places.bin", tickDir + "/places.bin");

    {
        int64_t now = 12 * 3600;
        Settings settings;

        settings.v[CFG_UTC_OFFSET] = 0;
        settings.v[CFG_NIGHT_START] = 20;
        settings.v[CFG_NIGHT_END] = 6;
        settings.v[CFG_NIGHT_MULT] = 20;

        EventLog log;
        assert(log.open(tickDir + "/events.log", err));

        HazardRuntime runtime(now);
        assert(runtime.open(tickDir, err));

        EventRec report{};
        report.evType = EV_REPORT;
        report.actorId = 1;
        report.targetId = 1;
        report.x = 2;
        report.y = 3;
        report.hazType = POTHOLE;
        report.severity = 4;
        report.time = now;
        report.valueB = now + 3600;

        assert(log.append(report, now) == 1);
        assert(redoHazardEvent(runtime.store, report));

        EventRec second = report;
        second.seq = 0;
        second.targetId = 2;
        second.x = 7;
        second.y = 3;
        second.valueB = now + 48 * 3600;

        assert(log.append(second, now) == 2);
        assert(redoHazardEvent(runtime.store, second));

        assert(runtime.rebuild(settings, now, err));

        int expiredCount = 0;
        int64_t oldVersion = runtime.mapVersion.getVersion();

        assert(runtime.tick(log, settings, report.valueB - 1, expiredCount, err));
        assert(expiredCount == 0);
        assert(runtime.grid.getActiveHazard(2, 3, POTHOLE) == 1);
        assert(log.lastSeq() == 2);

        std::cout << "PASS 14: Tick before expiry\n";

        assert(runtime.tick(log, settings, report.valueB, expiredCount, err));
        assert(expiredCount == 1);

        HazardRec hazard{};
        assert(runtime.store.get(1, hazard));
        assert(hazard.status == HAZARD_EXPIRED);
        assert(runtime.expiryManager.size() == 1);
        assert(runtime.undoManager.size(1) == 2);
        assert(runtime.recycleManager.empty());
        std::cout << "PASS 15: Automatic expiry at exact time\n";

        EventRec expiryEvent{};
        assert(log.lastSeq() == 3);
        assert(log.read(3, expiryEvent));
        assert(expiryEvent.evType == EV_EXPIRED);
        assert(expiryEvent.targetId == 1);
        assert(hazard.lastSeq == expiryEvent.seq);

        std::cout << "PASS 16: Expiry event persistence\n";

        assert(!runtime.bloom.maybe(hazardKey(2, 3, POTHOLE)));
        assert(runtime.bloom.maybe(hazardKey(7, 3, POTHOLE)));

        std::cout << "PASS 17: Bloom synchronization\n";

        assert(runtime.grid.getActiveHazard(2, 3, POTHOLE) == 0);
        assert(runtime.grid.getRisk(2, 3) == 0);
        assert(runtime.grid.getActiveHazard(7, 3, POTHOLE) == 2);
        assert(runtime.grid.getRisk(7, 3) == 2);

        std::cout << "PASS 18: Grid and risk synchronization\n";

        assert(runtime.tick(log, settings, report.valueB + 1, expiredCount, err));
        assert(expiredCount == 0);
        assert(log.lastSeq() == 3);

        std::cout << "PASS 19: Duplicate expiry prevention\n";
        assert(runtime.mapVersion.getVersion() == oldVersion + 1);
        oldVersion = runtime.mapVersion.getVersion();
        int64_t nightTime = 20 * 3600;

        assert(runtime.tick(log, settings, nightTime, expiredCount, err));
        assert(expiredCount == 0);
        assert(runtime.night);
        assert(runtime.grid.getRisk(7, 3) == 4);

        std::cout << "PASS 20: Automatic day to night transition\n";
        assert(runtime.mapVersion.getVersion() == oldVersion + 1);
        oldVersion = runtime.mapVersion.getVersion();
        int64_t dayTime = 24 * 3600 + 6 * 3600;
        assert(runtime.tick(log, settings, dayTime, expiredCount, err));
        assert(expiredCount == 0);
        assert(!runtime.night);
        assert(runtime.grid.getRisk(7, 3) == 2);

        std::cout << "PASS 21: Automatic night to day transition\n";
        assert(runtime.mapVersion.getVersion() == oldVersion + 1);
        std::cout << "PASS 22: Map version synchronization\n";
        oldVersion = runtime.mapVersion.getVersion();
        assert(runtime.tick(log, settings, dayTime + 10, expiredCount, err));
        assert(expiredCount == 0);
        assert(runtime.mapVersion.getVersion() == oldVersion);
        assert(log.lastSeq() == 3);
        std::cout << "PASS 23: Unchanged state protection\n";
    }

    std::filesystem::remove_all(tickDir);
    std::cout << "\nAll 23 runtime tests passed!\n";
    return 0;
}
