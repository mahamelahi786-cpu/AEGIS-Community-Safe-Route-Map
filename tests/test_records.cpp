#include "check.h"
#include "server/common/records.h"

int main() {
    // The static_asserts in records.h already checked every size at compile time.
    CHECK(sizeof(UserRec) == 112);
    CHECK(sizeof(HazardRec) == 48);
    CHECK(sizeof(EventRec) == 48);
    TEST_DONE();
}
