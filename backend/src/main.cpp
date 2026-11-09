/**
 * @file main.cpp
 *
 * Entry point for the Stock Market Backend. Loads an optional `.env` file,
 * creates the configuration and the application and runs it; a non-zero
 * exit code means startup failed.
 */

#include "app/Application.hpp"
#include "config/Config.hpp"

#include <cstdlib>
#include <exception>
#include <fstream>
#include <iostream>
#include <string>

namespace {

/** Trim spaces, tabs and a trailing carriage return from both ends. */
std::string trim(std::string text) {
    const char* blanks = " \t\r";
    std::size_t first = text.find_first_not_of(blanks);
    if (first == std::string::npos) return "";
    std::size_t last = text.find_last_not_of(blanks);
    return text.substr(first, last - first + 1);
}

/**
 * Load KEY=VALUE lines from `.env` (current directory, then its parent) into
 * the process environment. Variables that are already set win, so a real
 * environment variable always overrides the file. Matching surrounding
 * quotes are removed. Never prints values (they may be secrets).
 */
void loadDotEnv() {
    std::ifstream file(".env");
    if (!file) file.open("../.env");
    std::string line;
    while (std::getline(file, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        std::size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = trim(line.substr(0, eq));
        std::string value = trim(line.substr(eq + 1));
        if (value.size() >= 2 && (value.front() == '"' || value.front() == '\'') && value.back() == value.front()) {
            value = value.substr(1, value.size() - 2);
        }
        if (!key.empty()) setenv(key.c_str(), value.c_str(), 0);
    }
}

}  // namespace

int main() {
    try {
        loadDotEnv();
        config::Config cfg;
        app::Application application(cfg);
        return application.run() ? 0 : 1;
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << "\n";
        return 1;
    }
}
