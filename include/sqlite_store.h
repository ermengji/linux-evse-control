#pragma once
#include "charger_service.h"
#include <optional>
#include <sqlite3.h>
#include <string>
#include <cmath>

namespace evse{

    class SqliteStore{
        public:
        explicit SqliteStore(std::string databasePath);
        ~SqliteStore();

        SqliteStore(const SqliteStore &) = delete;
        SqliteStore &operator =(const SqliteStore &) = delete;

        bool saveChargingRecord(const ChargingRecord &record);

        std::optional<ChargingRecord> findChargingRecord(const std::string &seddionId)const;

        private:
        void initializeSchema();
        void execute(const char *sql) const;
        std::string databasePath_;
        sqlite3 *database_{nullptr};
    };
    
}