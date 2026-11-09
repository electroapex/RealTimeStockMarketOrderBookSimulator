/**
 * @file Schema.hpp
 *
 * Creates and migrates the MySQL schema.
 */

#pragma once

#include "database/connection/Database.hpp"

#include <string>

namespace database {

/**
 * @brief Idempotent schema creation plus in-place migration of older databases.
 *
 * `initialize()` is safe to run on every start: fresh databases get the
 * current tables; databases created by earlier versions are upgraded
 * without deleting any rows (see backend/migrations/001_utc_timestamps.sql
 * for the equivalent manual SQL).
 */
class Schema {
public:
    static bool initialize(Database& db, std::string& error);

private:
    static bool createTables(Database& db, std::string& error);
    static bool migrate(Database& db, std::string& error);
};

}  // namespace database
