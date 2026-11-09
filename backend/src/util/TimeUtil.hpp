/**
 * @file TimeUtil.hpp
 *
 * UTC time helpers. Every timestamp in the backend is stored and exchanged
 * as milliseconds since the Unix epoch (UTC) and serialised to clients as an
 * ISO-8601 string with a trailing "Z", so there is exactly one timezone
 * strategy across the database, the REST API and the WebSocket feed.
 */

#pragma once

#include <string>

namespace util {

/** Current time in milliseconds since the Unix epoch (UTC). */
long long nowMs();

/**
 * Format epoch milliseconds as ISO-8601 UTC, e.g. "2026-11-07T08:23:11.123Z".
 * Returns an empty string for values <= 0 (meaning "not set").
 */
std::string toIso8601(long long epochMs);

/** Format epoch milliseconds as a MySQL DATETIME(3) literal in UTC. */
std::string toSqlDateTime(long long epochMs);

/** Parse a MySQL DATETIME(3) string (assumed UTC) to epoch milliseconds. */
long long fromSqlDateTime(const std::string& text);

}  // namespace util
