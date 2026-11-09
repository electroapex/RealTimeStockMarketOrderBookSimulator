/**
 * @file Config.cpp
 *
 * Implementation of environment-based configuration loading.
 */

 /**
  * Config class declaration.
  */
#include "config/Config.hpp"

 /**
  * std::getenv and std::stoi are declared in <cstdlib>.
  */
#include <cstdlib>

namespace config {

/**
 * Reads BACKEND_HOST and BACKEND_PORT from environment variables.
 *
 * Uses immediately-invoked lambda expressions in the member initializer
 * list to evaluate each env var once at construction time. If a variable
 * is not set, a sensible default is used (0.0.0.0:8081).
 */
Config::Config()
 /**
  * host_ is initialized by a lambda that runs immediately.
  */
 /**
  * std::getenv returns a pointer to the env var value, or nullptr
  */
 /**
  * if the variable is not set. The ternary operator chooses the
  */
 /**
  * value or the default "0.0.0.0".
  */
    : host_([] {
          const char *val = std::getenv("BACKEND_HOST");
          return val ? std::string(val) : std::string("0.0.0.0");
      }())
 /**
  * port_ is initialized similarly. std::stoi converts the string
  */
 /**
  * to an integer. Default port is 8081.
  */
    , port_([] {
          const char *val = std::getenv("BACKEND_PORT");
          return val ? std::stoi(val) : 8081;
      }()) {
 /**
  * The constructor body is empty because all members are initialized
  */
 /**
  * in the initializer list above.
  */
}

 /**
  * Return the stored host string.
  */
std::string Config::host() const { return host_; }

 /**
  * Return the stored port number.
  */
int Config::port() const { return port_; }

}
