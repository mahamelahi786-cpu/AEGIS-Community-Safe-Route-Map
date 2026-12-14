#pragma once
#include <cstdint>

// Every binary file starts with this 16-byte header.
struct FileHeader {
    char     magic[4];      // always "AEGS"
    uint16_t version;       // currently 2
    uint16_t recordSize;    // bytes per record
    uint32_t recordCount;   // number of records
    uint32_t extra;         // map.bin: width * 65536 + height
};
static_assert(sizeof(FileHeader) == 16, "FileHeader must be 16 bytes");

// users.bin
struct UserRec {
    uint32_t id;
    uint32_t lastSeq;
    int64_t  createdAt;
    int64_t  windowStart;
    char     username[24];
    uint8_t  salt[16];
    uint8_t  hash[32];
    int32_t  reputation;
    uint32_t windowCount;
    uint8_t  role;          // 0 user, 1 admin
    uint8_t  status;
    uint8_t  reserved[6];
};
static_assert(sizeof(UserRec) == 112, "UserRec must be 112 bytes");

// sessions.bin
struct SessionRec {
    uint8_t  token[32];
    uint32_t userId;
    uint8_t  status;        // 1 live, 0 logged out
    uint8_t  reserved[3];
    int64_t  createdAt;
    int64_t  expiresAt;
};
static_assert(sizeof(SessionRec) == 56, "SessionRec must be 56 bytes");

// hazards.bin
struct HazardRec {
    uint32_t id;
    uint32_t reporterId;
    int64_t  createdAt;
    int64_t  expiresAt;
    int64_t  resolvedAt;
    uint32_t lastSeq;
    uint8_t  x;
    uint8_t  y;
    uint8_t  type;
    uint8_t  severity;
    uint8_t  status;        // 1 active, 2 fixed, 3 expired, 4 undone, 5 removed
    uint8_t  flags;         // bit 0: trust bonus already given
    uint16_t confirms;
    uint16_t fixedVotes;
    uint16_t reserved;
};
static_assert(sizeof(HazardRec) == 48, "HazardRec must be 48 bytes");

// map.bin
struct MapCell {
    uint8_t  terrain;       // 0 building, 1 road, 2 landmark
    uint8_t  zoneId;
    uint16_t streetId;
};
static_assert(sizeof(MapCell) == 4, "MapCell must be 4 bytes");

// places.bin
struct PlaceRec {
    uint16_t id;
    uint16_t parentId;
    uint8_t  kind;          // 1 city, 2 zone, 3 street, 4 landmark
    uint8_t  x;
    uint8_t  y;
    uint8_t  reserved;
    char     name[32];
};
static_assert(sizeof(PlaceRec) == 40, "PlaceRec must be 40 bytes");

// config.bin: 16 integer settings
struct ConfigRec {
    int32_t slot[16];
};
static_assert(sizeof(ConfigRec) == 64, "ConfigRec must be 64 bytes");

// events.log
struct EventRec {
    uint32_t seq;
    uint8_t  evType;
    uint8_t  hazType;
    uint8_t  x;
    uint8_t  y;
    int64_t  time;
    uint32_t actorId;
    uint32_t targetId;
    uint8_t  severity;
    uint8_t  reserved1[3];
    int32_t  valueA;
    int64_t  valueB;
    int32_t  valueC;
    uint32_t reserved2;
};
static_assert(sizeof(EventRec) == 48, "EventRec must be 48 bytes");

// events.idx: one entry for every 8th event
struct IdxRec {
    int64_t  time;
    uint32_t seq;
    uint32_t reserved;
};
static_assert(sizeof(IdxRec) == 16, "IdxRec must be 16 bytes");

// banned.bin
struct BannedRec {
    char name[24];
};
static_assert(sizeof(BannedRec) == 24, "BannedRec must be 24 bytes");

// Names for the config.bin slots.
enum ConfigSlot {
    CFG_REPORTS_X = 0,    CFG_WINDOW_MIN = 1,   CFG_EXPIRY_HOURS = 2,
    CFG_MIN_CONFIRMS = 3, CFG_NIGHT_MULT = 4,   CFG_NIGHT_START = 5,
    CFG_NIGHT_END = 6,    CFG_RISK_THRESH = 7,  CFG_MAX_SEVERITY = 8,
    CFG_REFRESH_SEC = 9,  CFG_LOCK_MODE = 10,   CFG_SNAPSHOT_EVERY = 11,
    CFG_UTC_OFFSET = 12,  CFG_SESSION_HOURS = 13
};
