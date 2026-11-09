/**
 * @file Config.hpp
 *
 * Application configuration for the Stock Market Backend.
 *
 * Reads configuration from environment variables with sensible defaults.
 * Only the values required for Phase 1 are exposed; database and WebSocket
 * settings will be added in later phases.
 */

#pragma once

#include <string>

namespace config {

/**
 * Holds runtime configuration values for the backend server.
 *
 * All values are populated once at startup from environment variables.
 */
class Config {
public:
    /**
     * Construct a Config and populate values from environment variables.
     */
    Config();

    /**
     * Server host address (e.g. "0.0.0.0").
     */
    std::string host() const;

    /**
     * Server port number (e.g. 8080).
     */
    int port() const;

private:
    std::string host_;
    int port_;
};

}
