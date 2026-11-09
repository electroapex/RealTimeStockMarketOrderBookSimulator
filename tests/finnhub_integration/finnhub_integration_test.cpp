// Test suite: Finnhub API integration (live market data)
//
// Usage:  finnhub_test [env_file] [output_dir]
//   env_file   path to the project-root .env  (default: ./.env)
//   output_dir where finnhub_results.json / .html are written (default: ./results)
//
// The API key is read ONLY from FINNHUB_API_KEY inside the given .env file.
// There is deliberately no fallback to the process environment or other paths.
//
// Compile (run_tests.sh does this for you):
//   g++ -std=c++17 -O2 -Ibackend/src -Ibackend/build/_deps/crow-src/include \
//       -Ibackend/build/_deps/asio-src/asio/include \
//       finnhub_integration_test.cpp -lcurl -pthread -o finnhub_test

#include <crow.h>

#include <cmath>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <curl/curl.h>

// ---------------------------------------------------------------------------
// Result bookkeeping
// ---------------------------------------------------------------------------

struct Check { std::string state; std::string msg; };           // state: ok | fail | skip
struct TestRec { std::string name; std::vector<Check> checks; };

struct QuoteRow {
    std::string symbol;
    bool ok = false;
    std::string error;
    double c = 0, d = 0, dp = 0, h = 0, l = 0, o = 0, pc = 0;
    bool has_change = false;
    long long t = 0;
};

struct CandleRow { long long t; double o, h, l, c, v; };

static std::vector<TestRec> g_tests;
static std::vector<QuoteRow> g_quotes;
static std::vector<CandleRow> g_candles;
static std::string g_candle_symbol, g_candle_status = "not run", g_candle_note;
static int g_failures = 0;   // failed checks
static int g_skips = 0;      // skipped checks

static void begin_test(const std::string& name) {
    g_tests.push_back({name, {}});
    std::cout << "\n=== Test: " << name << " ===" << std::endl;
}

static void record(const std::string& state, const std::string& msg, int line = 0) {
    g_tests.back().checks.push_back({state, msg});
    if (state == "ok") {
        std::cout << "  ok: " << msg << std::endl;
    } else if (state == "skip") {
        ++g_skips;
        std::cout << "  SKIP: " << msg << std::endl;
    } else {
        ++g_failures;
        std::cerr << "  FAIL: " << msg << " (line " << line << ")" << std::endl;
    }
}

#define CHECK(cond, msg) record((cond) ? "ok" : "fail", std::string(msg), __LINE__)

static bool test_failed(const TestRec& t) {
    for (auto& c : t.checks) if (c.state == "fail") return true;
    return false;
}
static bool test_all_skipped(const TestRec& t) {
    if (t.checks.empty()) return false;
    for (auto& c : t.checks) if (c.state != "skip") return false;
    return true;
}
static std::string test_status(const TestRec& t) {
    if (test_failed(t)) return "failed";
    if (test_all_skipped(t)) return "skipped";
    return "passed";
}

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static std::string fmt(double v, int prec = 2) {
    std::ostringstream os;
    os << std::fixed << std::setprecision(prec) << v;
    return os.str();
}

static std::string fmt_time(long long ts) {
    if (ts <= 0) return "-";
    std::time_t tt = static_cast<std::time_t>(ts);
    std::tm tm{};
#ifdef _WIN32
    gmtime_s(&tm, &tt);
#else
    gmtime_r(&tt, &tm);
#endif
    char buf[32];
    std::strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S UTC", &tm);
    return buf;
}

static std::string fmt_date(long long ts) {
    std::string s = fmt_time(ts);
    return s.size() >= 10 ? s.substr(0, 10) : s;
}

static std::string html_escape(const std::string& s) {
    std::string out;
    for (char ch : s) {
        switch (ch) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            default: out += ch;
        }
    }
    return out;
}

// Safe numeric read: false if key missing or not a JSON number (e.g. null).
template <typename J>
static bool get_num(J& json, const char* key, double& out) {
    if (!json.has(key)) return false;
    if (json[key].t() != crow::json::type::Number) return false;
    out = json[key].d();
    return true;
}

// ---------------------------------------------------------------------------
// HTTP GET using libcurl
// ---------------------------------------------------------------------------

struct CurlBuffer {
    std::string data;
    static size_t write_cb(char* ptr, size_t size, size_t nmemb, void* userp) {
        static_cast<CurlBuffer*>(userp)->data.append(ptr, size * nmemb);
        return size * nmemb;
    }
};

// Returns body. http_code is 0 on transport failure (error filled in).
static std::string http_get(const std::string& url, std::string& error, long& http_code) {
    CurlBuffer buf;
    error.clear();
    http_code = 0;
    CURL* curl = curl_easy_init();
    if (!curl) { error = "curl_easy_init failed"; return ""; }
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, CurlBuffer::write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &buf);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    CURLcode res = curl_easy_perform(curl);
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
    curl_easy_cleanup(curl);
    if (res != CURLE_OK) { error = curl_easy_strerror(res); http_code = 0; return ""; }
    if (http_code != 200) error = "HTTP " + std::to_string(http_code) + " (body: " + buf.data + ")";
    return buf.data;
}

// ---------------------------------------------------------------------------
// .env loading (project root only, no fallbacks)
// ---------------------------------------------------------------------------

static std::string read_key_from_env_file(const std::string& path, std::string& err) {
    std::ifstream f(path);
    if (!f) { err = "cannot open env file: " + path; return ""; }
    std::string line;
    while (std::getline(f, line)) {
        size_t start = line.find_first_not_of(" \t\r");
        if (start == std::string::npos || line[start] == '#') continue;
        if (line.compare(start, 7, "export ") == 0) {
            start = line.find_first_not_of(" \t", start + 7);
            if (start == std::string::npos) continue;
        }
        size_t eq = line.find('=', start);
        if (eq == std::string::npos) continue;
        std::string key = line.substr(start, eq - start);
        while (!key.empty() && (key.back() == ' ' || key.back() == '\t')) key.pop_back();
        if (key != "FINNHUB_API_KEY") continue;
        std::string val = line.substr(eq + 1);
        size_t vs = val.find_first_not_of(" \t");
        if (vs == std::string::npos) { err = "FINNHUB_API_KEY is empty in " + path; return ""; }
        size_t ve = val.find_last_not_of(" \t\r");
        val = val.substr(vs, ve - vs + 1);
        if (val.size() >= 2 && ((val.front() == '"' && val.back() == '"') ||
                                (val.front() == '\'' && val.back() == '\'')))
            val = val.substr(1, val.size() - 2);
        if (val.empty()) err = "FINNHUB_API_KEY is empty in " + path;
        return val;
    }
    err = "FINNHUB_API_KEY not found in " + path;
    return "";
}

// ---------------------------------------------------------------------------
// Tests
// ---------------------------------------------------------------------------

static void test_api_key_configured(const std::string& api_key, const std::string& env_path) {
    begin_test("Finnhub API key is configured");
    CHECK(!api_key.empty(), "FINNHUB_API_KEY loaded from " + env_path);
    std::cout << "  API key present (length=" << api_key.size() << ")" << std::endl;
}

// Full /quote validation for one symbol; stores the row for the report.
static void test_quote(const std::string& symbol, const std::string& api_key) {
    begin_test("Finnhub /quote for " + symbol);
    QuoteRow row;
    row.symbol = symbol;

    std::string url = "https://finnhub.io/api/v1/quote?symbol=" + symbol + "&token=" + api_key;
    std::string error;
    long code;
    std::string body = http_get(url, error, code);

    CHECK(code == 200, "HTTP 200 from /quote" + (error.empty() ? "" : " (" + error + ")"));
    if (code != 200) { row.error = error; g_quotes.push_back(row); return; }

    auto json = crow::json::load(body);
    CHECK(static_cast<bool>(json), "Response is valid JSON");
    if (!json) { row.error = "invalid JSON"; g_quotes.push_back(row); return; }

    double t_d = 0;
    bool have_all = get_num(json, "c", row.c) && get_num(json, "h", row.h) &&
                    get_num(json, "l", row.l) && get_num(json, "o", row.o) &&
                    get_num(json, "pc", row.pc) && get_num(json, "t", t_d);
    CHECK(have_all, "Response has numeric c, h, l, o, pc, t");
    if (!have_all) {
        std::cout << "  Raw response: " << body << std::endl;
        row.error = "missing fields";
        g_quotes.push_back(row);
        return;
    }
    row.t = static_cast<long long>(t_d);
    row.has_change = get_num(json, "d", row.d) && get_num(json, "dp", row.dp);
    if (!row.has_change) { row.d = row.c - row.pc; row.dp = row.pc ? row.d / row.pc * 100.0 : 0; }

    std::cout << "  " << symbol << " | Price $" << fmt(row.c) << " | Change " << std::showpos
              << fmt(row.d) << " (" << fmt(row.dp) << "%)" << std::noshowpos
              << " | Open $" << fmt(row.o) << " | High $" << fmt(row.h)
              << " | Low $" << fmt(row.l) << " | PrevClose $" << fmt(row.pc)
              << " | Time " << fmt_time(row.t) << std::endl;

    CHECK(row.c > 0 && row.h > 0 && row.l > 0 && row.o > 0 && row.pc > 0,
          "Price, open, high, low and previous close are all positive");
    CHECK(row.t > 0, "Timestamp is valid (" + fmt_time(row.t) + ")");
    CHECK(row.h >= row.l, "High >= Low");
    CHECK(row.h >= row.c && row.h >= row.o, "High >= Current and Open");
    CHECK(row.l <= row.c && row.l <= row.o, "Low <= Current and Open");
    row.ok = !test_failed(g_tests.back());
    g_quotes.push_back(row);
}

// /stock/candle: paid-tier endpoint on Finnhub. A 403 is reported as SKIP
// (plan restriction), not as a code failure.
static void test_candle(const std::string& symbol, const std::string& api_key) {
    begin_test("Finnhub /stock/candle for " + symbol + " (daily, last 30 days)");
    g_candle_symbol = symbol;

    long long now = static_cast<long long>(std::time(nullptr));
    long long from = now - 30LL * 24 * 60 * 60;
    std::string url = "https://finnhub.io/api/v1/stock/candle?symbol=" + symbol +
                      "&resolution=D&from=" + std::to_string(from) +
                      "&to=" + std::to_string(now) + "&token=" + api_key;
    std::string error;
    long code;
    std::string body = http_get(url, error, code);

    if (code == 403) {
        g_candle_status = "skipped";
        g_candle_note = "Finnhub returned 403: /stock/candle is not included in this API key's plan "
                        "(it requires a paid Finnhub plan). Quote data above is unaffected.";
        record("skip", "/stock/candle not available on this plan (HTTP 403) - " + body);
        return;
    }
    CHECK(code == 200, "HTTP 200 from /stock/candle" + (error.empty() ? "" : " (" + error + ")"));
    if (code != 200) { g_candle_status = "failed"; g_candle_note = error; return; }

    auto json = crow::json::load(body);
    CHECK(static_cast<bool>(json), "Response is valid JSON");
    if (!json) { g_candle_status = "failed"; g_candle_note = "invalid JSON"; return; }

    CHECK(json.has("s"), "Response contains status (s)");
    if (!json.has("s")) { g_candle_status = "failed"; g_candle_note = body; return; }
    std::string status = json["s"].s();
    if (status == "no_data") {
        g_candle_status = "no_data";
        g_candle_note = "Finnhub returned no_data for this range.";
        record("skip", "Candle status is no_data (market closed / no data in range)");
        return;
    }
    CHECK(status == "ok", "Candle status is 'ok' (got '" + status + "')");
    if (status != "ok") { g_candle_status = "failed"; g_candle_note = "status " + status; return; }

    bool have = json.has("c") && json.has("h") && json.has("l") && json.has("o") &&
                json.has("t") && json.has("v");
    CHECK(have, "Response contains c, h, l, o, t, v arrays");
    if (!have) { g_candle_status = "failed"; return; }

    auto& cs = json["c"]; auto& hs = json["h"]; auto& ls = json["l"];
    auto& os = json["o"]; auto& ts = json["t"]; auto& vs = json["v"];
    size_t n = cs.size();
    CHECK(n > 0, "Received " + std::to_string(n) + " candles");
    CHECK(hs.size() == n && ls.size() == n && os.size() == n && ts.size() == n && vs.size() == n,
          "All candle arrays have equal length");
    if (n == 0 || hs.size() != n || ls.size() != n || os.size() != n || ts.size() != n || vs.size() != n) {
        g_candle_status = "failed";
        return;
    }

    bool prices_ok = true, order_ok = true, ts_ok = true;
    for (size_t i = 0; i < n; ++i) {
        CandleRow r{static_cast<long long>(ts[i].d()), os[i].d(), hs[i].d(), ls[i].d(), cs[i].d(), vs[i].d()};
        if (!(r.c > 0 && r.h > 0 && r.l > 0 && r.o > 0)) prices_ok = false;
        if (!(r.h >= r.l && r.h >= r.c && r.h >= r.o && r.l <= r.c && r.l <= r.o)) order_ok = false;
        if (r.t <= 0 || (i > 0 && r.t < g_candles.back().t)) ts_ok = false;
        g_candles.push_back(r);
    }
    CHECK(prices_ok, "All candle open/high/low/close values are positive");
    CHECK(order_ok, "Every candle satisfies low <= open,close <= high");
    CHECK(ts_ok, "Timestamps are valid and non-decreasing");

    std::cout << "  Date        Open      High      Low       Close     Volume" << std::endl;
    for (auto& r : g_candles)
        std::cout << "  " << fmt_date(r.t) << "  " << std::setw(8) << fmt(r.o) << "  " << std::setw(8)
                  << fmt(r.h) << "  " << std::setw(8) << fmt(r.l) << "  " << std::setw(8) << fmt(r.c)
                  << "  " << fmt(r.v, 0) << std::endl;
    g_candle_status = test_failed(g_tests.back()) ? "failed" : "ok";
}

// ---------------------------------------------------------------------------
// Report writers (JSON + HTML are produced here so the data is shown properly)
// ---------------------------------------------------------------------------

static std::string now_iso() {
    std::time_t tt = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    gmtime_s(&tm, &tt);
#else
    gmtime_r(&tt, &tm);
#endif
    char buf[32];
    std::strftime(buf, sizeof buf, "%Y-%m-%dT%H:%M:%SZ", &tm);
    return buf;
}

static void write_json(const std::string& path, const std::string& status, int exit_code,
                       const std::string& generated) {
    crow::json::wvalue j;
    j["suite"] = "finnhub_integration";
    j["status"] = status;
    j["exit_code"] = exit_code;
    j["generated_at"] = generated;
    j["failed_checks"] = g_failures;
    j["skipped_checks"] = g_skips;

    for (size_t i = 0; i < g_quotes.size(); ++i) {
        auto& q = g_quotes[i];
        j["quotes"][i]["symbol"] = q.symbol;
        j["quotes"][i]["ok"] = q.ok;
        if (!q.error.empty()) j["quotes"][i]["error"] = q.error;
        j["quotes"][i]["current"] = q.c;
        j["quotes"][i]["change"] = q.d;
        j["quotes"][i]["change_percent"] = q.dp;
        j["quotes"][i]["open"] = q.o;
        j["quotes"][i]["high"] = q.h;
        j["quotes"][i]["low"] = q.l;
        j["quotes"][i]["previous_close"] = q.pc;
        j["quotes"][i]["timestamp"] = static_cast<long long>(q.t);
        j["quotes"][i]["time_utc"] = fmt_time(q.t);
    }

    j["candles"]["symbol"] = g_candle_symbol;
    j["candles"]["status"] = g_candle_status;
    j["candles"]["note"] = g_candle_note;
    for (size_t i = 0; i < g_candles.size(); ++i) {
        auto& r = g_candles[i];
        j["candles"]["rows"][i]["date"] = fmt_date(r.t);
        j["candles"]["rows"][i]["timestamp"] = static_cast<long long>(r.t);
        j["candles"]["rows"][i]["open"] = r.o;
        j["candles"]["rows"][i]["high"] = r.h;
        j["candles"]["rows"][i]["low"] = r.l;
        j["candles"]["rows"][i]["close"] = r.c;
        j["candles"]["rows"][i]["volume"] = r.v;
    }

    for (size_t i = 0; i < g_tests.size(); ++i) {
        j["tests"][i]["name"] = g_tests[i].name;
        j["tests"][i]["status"] = test_status(g_tests[i]);
        for (size_t k = 0; k < g_tests[i].checks.size(); ++k) {
            j["tests"][i]["checks"][k]["state"] = g_tests[i].checks[k].state;
            j["tests"][i]["checks"][k]["message"] = g_tests[i].checks[k].msg;
        }
    }
    std::ofstream(path) << j.dump() << "\n";
}

static void write_html(const std::string& path, const std::string& status, int exit_code,
                       const std::string& generated) {
    std::ofstream f(path);
    f << "<!DOCTYPE html>\n<html lang=\"en\"><head><meta charset=\"utf-8\">\n"
         "<title>Finnhub Integration Test Results</title>\n<style>\n"
         "body{font-family:Arial,Helvetica,sans-serif;margin:2rem;background:#f5f5f5;color:#222}\n"
         "h1{color:#1f3864}h2{color:#1f3864;margin-top:2rem}\n"
         ".badge{font-weight:bold;padding:.3rem .8rem;border-radius:4px;display:inline-block}\n"
         ".passed,.ok{background:#d4edda;color:#155724}.failed,.fail{background:#f8d7da;color:#721c24}\n"
         ".skipped,.skip,.no_data{background:#fff3cd;color:#856404}\n"
         "table{border-collapse:collapse;background:#fff;margin:.5rem 0}\n"
         "th,td{border:1px solid #ccc;padding:.4rem .8rem;text-align:right}\n"
         "th{background:#1f3864;color:#fff}td:first-child,th:first-child{text-align:left}\n"
         ".up{color:#0a7a2f}.down{color:#b00020}.meta{color:#555;font-size:.9rem}\n"
         "li.ok::before{content:'\\2713  '}li.fail::before{content:'\\2717  '}li.skip::before{content:'\\2013  '}\n"
         "ul{list-style:none;padding-left:1rem}li{margin:.1rem 0;padding:.1rem .4rem;border-radius:3px;width:fit-content}\n"
         "</style></head><body>\n"
         "<h1>Finnhub API Integration Test Results</h1>\n";
    f << "<p><span class=\"badge " << status << "\">" << status << " (exit code " << exit_code
      << ")</span></p>\n<p class=\"meta\">Generated at " << generated << " &middot; "
      << g_failures << " failed check(s), " << g_skips << " skipped</p>\n";

    f << "<h2>Live Quotes</h2>\n<table><tr><th>Symbol</th><th>Price</th><th>Change</th><th>Change %</th>"
         "<th>Open</th><th>High</th><th>Low</th><th>Prev Close</th><th>Quote Time</th><th>Checks</th></tr>\n";
    for (auto& q : g_quotes) {
        if (q.error.empty() || q.c != 0) {
            const char* cls = q.d >= 0 ? "up" : "down";
            f << "<tr><td><b>" << html_escape(q.symbol) << "</b></td><td>$" << fmt(q.c) << "</td><td class=\""
              << cls << "\">" << (q.d >= 0 ? "+" : "") << fmt(q.d) << "</td><td class=\"" << cls << "\">"
              << (q.dp >= 0 ? "+" : "") << fmt(q.dp) << "%</td><td>$" << fmt(q.o) << "</td><td>$" << fmt(q.h)
              << "</td><td>$" << fmt(q.l) << "</td><td>$" << fmt(q.pc) << "</td><td>" << fmt_time(q.t)
              << "</td><td><span class=\"badge " << (q.ok ? "ok" : "fail") << "\">" << (q.ok ? "pass" : "fail")
              << "</span></td></tr>\n";
        } else {
            f << "<tr><td><b>" << html_escape(q.symbol) << "</b></td><td colspan=\"8\" style=\"text-align:left\">"
              << html_escape(q.error) << "</td><td><span class=\"badge fail\">fail</span></td></tr>\n";
        }
    }
    f << "</table>\n";

    f << "<h2>Candles" << (g_candle_symbol.empty() ? "" : " &mdash; " + html_escape(g_candle_symbol))
      << " <span class=\"badge " << g_candle_status << "\">" << html_escape(g_candle_status) << "</span></h2>\n";
    if (!g_candle_note.empty()) f << "<p>" << html_escape(g_candle_note) << "</p>\n";
    if (!g_candles.empty()) {
        f << "<table><tr><th>Date</th><th>Open</th><th>High</th><th>Low</th><th>Close</th><th>Volume</th></tr>\n";
        for (auto& r : g_candles)
            f << "<tr><td>" << fmt_date(r.t) << "</td><td>$" << fmt(r.o) << "</td><td>$" << fmt(r.h)
              << "</td><td>$" << fmt(r.l) << "</td><td>$" << fmt(r.c) << "</td><td>" << fmt(r.v, 0) << "</td></tr>\n";
        f << "</table>\n";
    }

    f << "<h2>Test Details</h2>\n";
    for (auto& t : g_tests) {
        std::string st = test_status(t);
        f << "<h3>" << html_escape(t.name) << " <span class=\"badge " << st << "\">" << st << "</span></h3>\n<ul>\n";
        for (auto& c : t.checks) f << "<li class=\"" << c.state << "\">" << html_escape(c.msg) << "</li>\n";
        f << "</ul>\n";
    }
    f << "<p class=\"meta\">Raw console output: test_raw_output.txt</p>\n</body></html>\n";
}

// ---------------------------------------------------------------------------
// Main
// ---------------------------------------------------------------------------

int main(int argc, char** argv) {
    std::string env_path = argc > 1 ? argv[1] : ".env";
    std::string out_dir = argc > 2 ? argv[2] : "results";

    std::cout << "==========================================" << std::endl;
    std::cout << " Finnhub API Integration Test Suite" << std::endl;
    std::cout << "==========================================" << std::endl;

    std::string err;
    std::string api_key = read_key_from_env_file(env_path, err);
    if (api_key.empty()) {
        std::cerr << "\nERROR: " << err << std::endl;
        std::cerr << "  Add this line to the project-root .env file:  FINNHUB_API_KEY=your_key" << std::endl;
        return 2;
    }
    std::cout << "API key loaded from " << env_path << " (length=" << api_key.size() << ")" << std::endl;

    if (curl_global_init(CURL_GLOBAL_DEFAULT) != 0) {
        std::cerr << "ERROR: curl_global_init failed" << std::endl;
        return 3;
    }

    const std::vector<std::string> symbols = {"AAPL", "MSFT", "GOOGL", "TSLA", "NVDA"};

    test_api_key_configured(api_key, env_path);
    for (auto& s : symbols) test_quote(s, api_key);
    test_candle("AAPL", api_key);

    curl_global_cleanup();

    int passed = 0, failed = 0, skipped = 0;
    for (auto& t : g_tests) {
        std::string st = test_status(t);
        if (st == "passed") ++passed; else if (st == "failed") ++failed; else ++skipped;
    }
    int exit_code = failed == 0 ? 0 : 1;
    std::string status = failed == 0 ? "passed" : "failed";

    std::cout << "\n==========================================" << std::endl;
    std::cout << " Results: " << passed << " passed, " << failed << " failed, " << skipped
              << " skipped (of " << g_tests.size() << " tests)" << std::endl;
    std::cout << (failed == 0 ? "========== NO FAILURES ==========" : "========== FAILURES ==========") << std::endl;
    std::cout << "==========================================" << std::endl;

    std::error_code ec;
    std::filesystem::create_directories(out_dir, ec);
    std::string generated = now_iso();
    write_json(out_dir + "/finnhub_results.json", status, exit_code, generated);
    write_html(out_dir + "/finnhub_results.html", status, exit_code, generated);

    return exit_code;
}
