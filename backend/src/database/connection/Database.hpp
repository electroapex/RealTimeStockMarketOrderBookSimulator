/**
 * @file Database.hpp
 *
 * Thread-safe MySQL/MariaDB connection wrapper.
 */

#pragma once

#include <mysql/mysql.h>

#include <functional>
#include <mutex>
#include <string>
#include <vector>

namespace database {

/** One result row; NULL columns are returned as empty strings. */
using Row = std::vector<std::string>;

/**
 * @brief A single MySQL connection shared by all repositories.
 *
 * Crow serves requests on several threads, and a MYSQL handle must never be
 * used by two threads at once. Every public operation therefore takes a
 * recursive mutex, and `transaction()` holds it for the whole unit of work
 * so a transaction can never interleave with another thread's statements.
 *
 * The session time zone is forced to UTC on every (re)connect so DATETIME
 * values always mean UTC.
 */
class Database {
public:
    Database() = default;
    ~Database();
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    /** Connect and select (creating it if needed) the configured database. */
    bool connect(const std::string& host, int port, const std::string& database,
                 const std::string& user, const std::string& password, std::string& error);

    void disconnect();

    /** True when the server is reachable; transparently reconnects if it is not. */
    bool ensureConnected(std::string& error);

    /** Execute a statement with no result set. */
    bool execute(const std::string& sql, std::string& error);

    /** Execute a SELECT and collect all rows. */
    bool query(const std::string& sql, std::vector<Row>& rows, std::string& error);

    /** Escape a string for use inside a single-quoted SQL literal. */
    std::string escape(const std::string& value);

    /** Single-quoted, escaped SQL string literal. */
    std::string quote(const std::string& value);

    /** Single demo account id used by this simulator (centralized). */
    static int defaultAccountId() { return 1; }

    /**
     * Run `work` inside one transaction: COMMIT when it returns true,
     * ROLLBACK when it returns false or throws.
     */
    bool transaction(const std::function<bool(std::string&)>& work, std::string& error);

    /** Lock held by repositories around multi-statement reads. */
    std::recursive_mutex& mutex() { return mutex_; }

private:
    bool runQuery(const std::string& sql, std::string& error);

    std::recursive_mutex mutex_;
    MYSQL* conn_ = nullptr;
    std::string host_, database_, user_, password_;
    int port_ = 3306;
};

}  // namespace database
