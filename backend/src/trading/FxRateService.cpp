#include "trading/FxRateService.hpp"

#include <crow.h>

#include <chrono>
#include <thread>

#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <thread>

namespace trading {

namespace {

std::string runCurl(const std::string& url) {
    std::string command = "curl -s --max-time 5 \"" + url + "\"";
    FILE* pipe = popen(command.c_str(), "r");
    if (!pipe) return "";
    char buffer[4096];
    std::string result;
    while (fgets(buffer, sizeof(buffer), pipe) != nullptr) result += buffer;
    pclose(pipe);
    return result;
}

}  // namespace

FxRateService::FxRateService(database::Database& db) : db_(db) {}

FxRateService::~FxRateService() { stop(); }

void FxRateService::start() {
    refresh();
    running_ = true;
    thread_ = std::thread(&FxRateService::loop, this);
}

void FxRateService::stop() {
    running_ = false;
    wake_.notify_all();
    if (thread_.joinable()) thread_.join();
}

void FxRateService::loop() {
    while (running_) {
        std::unique_lock<std::mutex> lock(wakeMutex_);
        if (wake_.wait_for(lock, std::chrono::minutes(5), [this] { return !running_.load(); })) break;
        lock.unlock();
        refresh();
    }
}

void FxRateService::refresh() {
    std::string body = runCurl("https://api.frankfurter.app/latest?from=USD");
    if (body.empty()) return;
    auto json = crow::json::load(body);
    if (!json || !json.has("rates") || json["rates"].t() != crow::json::type::Object) return;

    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& item : json["rates"]) {
        if (item.t() != crow::json::type::Number) continue;
        std::string quote = std::string(item.key());
        rates_["USD_" + quote] = item.d();
    }
    rates_["USD_USD"] = 1.0;
    stale_ = false;
}

double FxRateService::rate(const std::string& from, const std::string& to, bool& stale) const {
    if (from == to) { stale = stale_; return 1.0; }
    std::lock_guard<std::mutex> lock(mutex_);
    stale = stale_;
    auto fromIt = rates_.find("USD_" + from);
    auto toIt = rates_.find("USD_" + to);
    if (fromIt == rates_.end() || toIt == rates_.end()) {
        stale = true;
        return 1.0; // fallback; documented limitation
    }
    return toIt->second / fromIt->second;
}

}  // namespace trading