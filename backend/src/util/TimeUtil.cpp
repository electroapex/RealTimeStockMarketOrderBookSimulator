/**
 * @file TimeUtil.cpp
 *
 * Implementation of the UTC time helpers.
 */

#include "util/TimeUtil.hpp"

#include <chrono>
#include <cstdio>
#include <ctime>

namespace util {

long long nowMs() {
    auto now = std::chrono::system_clock::now().time_since_epoch();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now).count();
}

std::string toSqlDateTime(long long epochMs) {
    std::time_t seconds = static_cast<std::time_t>(epochMs / 1000);
    int millis = static_cast<int>(epochMs % 1000);
    std::tm parts{};
    gmtime_r(&seconds, &parts);
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d %02d:%02d:%02d.%03d",
                  parts.tm_year + 1900, parts.tm_mon + 1, parts.tm_mday,
                  parts.tm_hour, parts.tm_min, parts.tm_sec, millis);
    return buffer;
}

std::string toIso8601(long long epochMs) {
    if (epochMs <= 0) return "";
    std::string text = toSqlDateTime(epochMs);
    text[10] = 'T';
    return text + "Z";
}

long long fromSqlDateTime(const std::string& text) {
    int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
    int consumed = 0;
    if (std::sscanf(text.c_str(), "%d-%d-%d %d:%d:%d%n", &year, &month, &day, &hour, &minute, &second,
                    &consumed) != 6) {
        return 0;
    }
    // Optional fractional seconds: ".123" (DATETIME(3)) or ".123456" (DATE_FORMAT %f).
    // Only the first three digits are milliseconds, so read them as text.
    int millis = 0;
    if (text.size() > static_cast<std::size_t>(consumed) && text[consumed] == '.') {
        int digits = 0;
        for (std::size_t i = consumed + 1; i < text.size() && digits < 3 && text[i] >= '0' && text[i] <= '9'; ++i) {
            millis = millis * 10 + (text[i] - '0');
            ++digits;
        }
        while (digits++ < 3) millis *= 10;
    }
    std::tm parts{};
    parts.tm_year = year - 1900;
    parts.tm_mon = month - 1;
    parts.tm_mday = day;
    parts.tm_hour = hour;
    parts.tm_min = minute;
    parts.tm_sec = second;
    return static_cast<long long>(timegm(&parts)) * 1000 + millis;
}

}  // namespace util
