/**
 * @file DatabaseConfig.cpp
 *
 * Loads database configuration from environment variables.
 */

#include "database/config/DatabaseConfig.hpp"

#include <cstdlib>
#include <string>

namespace database {

DatabaseConfig loadDatabaseConfig() {
 /**
  * Start with default values defined in the struct.
  */
    DatabaseConfig cfg;

 /**
  * If DB_HOST is set, override the default host.
  */
    if (const char* v = std::getenv("DB_HOST")) cfg.host = v;

 /**
  * If DB_PORT is set, convert it to int and override.
  */
    if (const char* v = std::getenv("DB_PORT")) cfg.port = std::stoi(v);

 /**
  * If DB_NAME is set, override the database name.
  */
    if (const char* v = std::getenv("DB_NAME")) cfg.database = v;

 /**
  * If DB_USER is set, override the username.
  */
    if (const char* v = std::getenv("DB_USER")) cfg.user = v;

 /**
  * If DB_PASSWORD is set, override the password.
  */
    if (const char* v = std::getenv("DB_PASSWORD")) cfg.password = v;

 /**
  * Return the populated config.
  */
    return cfg;
}

}
