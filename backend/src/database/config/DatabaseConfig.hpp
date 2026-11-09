/**
 * @file DatabaseConfig.hpp
 *
 * Database layer component.
 */

#pragma once

#include <string>

namespace database {

/**
 * @brief Database connection parameters loaded from environment.
 */
struct DatabaseConfig {
    std::string host = "127.0.0.1";
    int port = 3306;
    std::string database = "stock_market";
    std::string user = "root";
    std::string password;
};

/**
 * Load database configuration from environment variables (DB_HOST, DB_PORT, DB_NAME, DB_USER, DB_PASSWORD).
 */
DatabaseConfig loadDatabaseConfig();

}