/**
 * @file Sha256.hpp
 *
 * Small, dependency-free SHA-256 implementation used to verify the Phase 2
 * historical dataset manifest checksums.
 */

#pragma once

#include <string>

namespace util {

/** Lower-case hexadecimal SHA-256 digest of `data`. */
std::string sha256Hex(const std::string& data);

/** Lower-case hexadecimal SHA-256 digest of a file. Returns "" when unreadable. */
std::string sha256FileHex(const std::string& path);

}  // namespace util
