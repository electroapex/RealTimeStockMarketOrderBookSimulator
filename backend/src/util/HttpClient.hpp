/**
 * @file HttpClient.hpp
 *
 * Minimal HTTPS GET helper used by the live market-data provider.
 */

#pragma once

#include <string>
#include <vector>

namespace util {

/**
 * Perform an HTTP(S) GET using the system `curl` binary.
 *
 * curl is started with fork/exec (never through a shell) and receives the
 * URL and headers through its stdin config (`-K -`), so user-controlled
 * text cannot be interpreted as shell syntax and API keys never appear in
 * the process argument list.
 *
 * @param url Request URL. Must not contain quotes or line breaks.
 * @param headers Extra request headers ("Name: value").
 * @param timeoutSeconds Hard limit for the whole request.
 * @param body Receives the response body on success.
 * @param error Receives a message on failure.
 * @return true when curl exited successfully with an HTTP status < 400.
 */
bool httpGet(const std::string& url, const std::vector<std::string>& headers,
             int timeoutSeconds, std::string& body, std::string& error);

}  // namespace util
