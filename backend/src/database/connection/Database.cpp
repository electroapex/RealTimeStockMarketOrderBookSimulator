/**
 * @file Database.cpp
 *
 * MySQL connection wrapper implementation.
 */

#include "database/connection/Database.hpp"

namespace database {

Database::~Database() { disconnect(); }

bool Database::connect(const std::string& host, int port, const std::string& database,
                       const std::string& user, const std::string& password, std::string& error) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    host_ = host;
    port_ = port;
    database_ = database;
    user_ = user;
    password_ = password;

    disconnect();
    conn_ = mysql_init(nullptr);
    if (conn_ == nullptr) {
        error = "mysql_init failed";
        return false;
    }
    mysql_options(conn_, MYSQL_SET_CHARSET_NAME, "utf8mb4");

    // Connect without a database first so it can be created on a fresh server.
    if (mysql_real_connect(conn_, host.c_str(), user.c_str(), password.c_str(), nullptr,
                           static_cast<unsigned int>(port), nullptr, 0) == nullptr) {
        error = mysql_error(conn_);
        disconnect();
        return false;
    }
    if (!runQuery("CREATE DATABASE IF NOT EXISTS `" + database + "` CHARACTER SET utf8mb4", error) ||
        mysql_select_db(conn_, database.c_str()) != 0) {
        if (error.empty()) error = mysql_error(conn_);
        disconnect();
        return false;
    }
    // Timestamps are stored and compared in UTC only.
    if (!runQuery("SET time_zone = '+00:00'", error)) {
        disconnect();
        return false;
    }
    return true;
}

void Database::disconnect() {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (conn_ != nullptr) {
        mysql_close(conn_);
        conn_ = nullptr;
    }
}

bool Database::ensureConnected(std::string& error) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (conn_ != nullptr && mysql_ping(conn_) == 0) return true;
    if (host_.empty()) {
        error = "database is not configured";
        return false;
    }
    return connect(host_, port_, database_, user_, password_, error);
}

bool Database::runQuery(const std::string& sql, std::string& error) {
    if (conn_ == nullptr) {
        error = "database is not connected";
        return false;
    }
    if (mysql_real_query(conn_, sql.c_str(), sql.size()) != 0) {
        error = mysql_error(conn_);
        return false;
    }
    return true;
}

bool Database::execute(const std::string& sql, std::string& error) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    return runQuery(sql, error);
}

bool Database::query(const std::string& sql, std::vector<Row>& rows, std::string& error) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    rows.clear();
    if (!runQuery(sql, error)) return false;
    MYSQL_RES* result = mysql_store_result(conn_);
    if (result == nullptr) {
        error = mysql_error(conn_);
        return error.empty();  // no result set is not an error for non-SELECT statements
    }
    unsigned int columns = mysql_num_fields(result);
    MYSQL_ROW row;
    while ((row = mysql_fetch_row(result)) != nullptr) {
        Row values;
        values.reserve(columns);
        for (unsigned int i = 0; i < columns; ++i) values.emplace_back(row[i] ? row[i] : "");
        rows.push_back(std::move(values));
    }
    mysql_free_result(result);
    return true;
}

std::string Database::escape(const std::string& value) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    std::string out(value.size() * 2 + 1, '\0');
    unsigned long length = mysql_real_escape_string(conn_, &out[0], value.c_str(),
                                                    static_cast<unsigned long>(value.size()));
    out.resize(length);
    return out;
}

std::string Database::quote(const std::string& value) { return "'" + escape(value) + "'"; }

bool Database::transaction(const std::function<bool(std::string&)>& work, std::string& error) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (!ensureConnected(error)) return false;
    if (!runQuery("START TRANSACTION", error)) return false;
    bool ok = false;
    try {
        ok = work(error);
    } catch (const std::exception& e) {
        error = e.what();
    }
    if (ok && runQuery("COMMIT", error)) return true;
    std::string ignored;
    runQuery("ROLLBACK", ignored);
    return false;
}

}  // namespace database
