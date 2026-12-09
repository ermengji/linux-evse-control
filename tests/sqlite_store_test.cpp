#include "sqlite_store.h"

#include <cassert>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <string>
#include <unistd.h>


namespace {

bool nearlyEqual(double left, double right) {
    return std::fabs(left - right) < 1e-9;
}

}


int main() {
    const std::string databasePath =
        "/tmp/linux-evse-control-sqlite-" +
        std::to_string(::getpid()) +
        ".db";

    std::filesystem::remove(databasePath);

    const evse::ChargingRecord originalRecord{
        "session-001",
        1,
        7.04,
        352.0
    };

    {
        evse::SqliteStore store(databasePath);

        const auto missingRecord =
            store.findChargingRecord("not-existing");

        assert(!missingRecord.has_value());

        const bool firstInsert =
            store.saveChargingRecord(originalRecord);

        assert(firstInsert);

        const evse::ChargingRecord duplicateRecord{
            "session-001",
            99,
            999.0,
            99999.0
        };

        const bool duplicateInsert =
            store.saveChargingRecord(duplicateRecord);

        assert(!duplicateInsert);

        const auto storedRecord =
            store.findChargingRecord("session-001");

        assert(storedRecord.has_value());
        assert(storedRecord->sessionId == "session-001");
        assert(storedRecord->gunId == 1);
        assert(nearlyEqual(storedRecord->energyKwh, 7.04));
        assert(nearlyEqual(storedRecord->costCents, 352.0));
    }

    {
        evse::SqliteStore reopenedStore(databasePath);

        const auto persistedRecord =
            reopenedStore.findChargingRecord("session-001");

        assert(persistedRecord.has_value());
        assert(persistedRecord->sessionId == "session-001");
        assert(persistedRecord->gunId == 1);
        assert(nearlyEqual(persistedRecord->energyKwh, 7.04));
        assert(nearlyEqual(persistedRecord->costCents, 352.0));
    }

    std::filesystem::remove(databasePath);

    std::cout << "sqlite store test passed\n";

    return 0;
}