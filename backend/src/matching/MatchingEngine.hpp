/**
 * @file MatchingEngine.hpp
 *
 * In-memory price-time-priority matching engine.
 */

#pragma once

#include "dsa/data-structures/hash-table/HashTable.hpp"
#include "dsa/data-structures/heap/Heap.hpp"
#include "dsa/data-structures/queue/Queue.hpp"
#include "orderbook/Order.hpp"
#include "orderbook/OrderBook.hpp"

#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace matching {

/** Everything one engine operation changed. Used for persistence and events. */
struct MatchResult {
    orderbook::Order order;                  ///< Final state of the submitted/cancelled order.
    std::vector<orderbook::Order> changed;   ///< Every order whose state changed (incl. `order`).
    std::vector<orderbook::Trade> trades;    ///< Trades generated, in execution order.
};

/** Depth snapshot of one instrument (bids best-first, asks best-first). */
struct BookSnapshot {
    std::string symbol;
    std::vector<std::pair<double, int>> bids;
    std::vector<std::pair<double, int>> asks;
};

/**
 * Persists a MatchResult atomically. Returning false (with an error message)
 * makes the engine undo the operation in memory, so memory and database
 * can never disagree about an accepted order.
 */
using PersistFn = std::function<bool(const MatchResult&, std::string&)>;

/** Outcome of a submit/cancel call. */
enum class Outcome { Ok, NotFound, Rejected, PersistFailed };

/**
 * @brief Matches buy and sell orders per instrument.
 *
 * Data structures (all from `dsa/`):
 *  - `dsa::Queue`      FIFO arrival queue; every order is matched in arrival order.
 *  - `dsa::Heap`       per-instrument bid heap (highest price, then earliest) and
 *                      ask heap (lowest price, then earliest) = price-time priority.
 *  - `dsa::HashTable`  order lookup by id in O(1).
 *  - `orderbook::OrderBook` (BST) aggregated price levels used for depth display.
 *
 * Trades execute at the resting order's price. A limit order's unfilled
 * remainder rests in the book; a market order's remainder is cancelled.
 *
 * Advanced orders:
 *  - Time in force: GTC rests, IOC cancels whatever cannot fill immediately,
 *    FOK is rejected (cancelled, nothing traded) unless the whole quantity is
 *    available at an acceptable price right now.
 *  - Stop / stop-limit: held in two more heaps per instrument (buy stops by
 *    lowest trigger, sell stops by highest trigger) until `activateStop` sees a
 *    market price that reaches the trigger; then the order is matched like a
 *    market / limit order.
 *
 * Thread safety: one recursive mutex serialises every public call, so
 * concurrent HTTP requests are matched one at a time in arrival order.
 */
class MatchingEngine {
public:
    MatchingEngine();

    /** Resume id sequences after a restart so new ids never collide with stored rows. */
    void setSequences(long long lastOrderNumber, long long lastTradeNumber);

    /**
     * Assign id/sequence/timestamps, match the order, then call `persist`.
     * On persistence failure everything is rolled back and PersistFailed is returned.
     */
    Outcome submitOrder(orderbook::Order order, const PersistFn& persist,
                        MatchResult& result, std::string& error);

    /**
     * Cancel a resting order. NotFound = unknown to the engine (the caller may
     * check the database for an already-closed order), Rejected = already
     * filled or cancelled.
     */
    Outcome cancelOrder(const std::string& orderId, const PersistFn& persist,
                        MatchResult& result, std::string& error);

    std::optional<orderbook::Order> getOrder(const std::string& orderId) const;

    /** Depth snapshot; an unknown symbol yields empty sides. */
    BookSnapshot snapshot(const std::string& symbol) const;

    /** Orders still open (pending or partially filled) in memory. */
    std::vector<orderbook::Order> openOrders() const;

    /**
     * Activate at most one waiting stop order of `symbol` whose trigger is reached by
     * `price` (buy stop: price >= trigger; sell stop: price <= trigger), match it and
     * persist the result. Returns NotFound when no stop is triggered (the normal case),
     * Ok when one was activated, PersistFailed if it could not be stored (it stays waiting).
     * Callers loop until NotFound.
     */
    Outcome activateStop(const std::string& symbol, double price, const PersistFn& persist,
                         MatchResult& result, std::string& error);

    /** Put a persisted open order back into the book without matching or persisting. */
    void recoverOrder(const orderbook::Order& order);

private:
    /** Per-instrument state: price levels plus the two priority heaps. */
    struct SymbolState {
        explicit SymbolState(const std::string& symbol);
        orderbook::OrderBook levels;
        dsa::Heap<orderbook::Order> bids;
        dsa::Heap<orderbook::Order> asks;
        dsa::Heap<orderbook::Order> buyStops;   ///< waiting buy stops, lowest trigger first
        dsa::Heap<orderbook::Order> sellStops;  ///< waiting sell stops, highest trigger first
    };

    /** Undo log for one operation (see rollback()). */
    struct Journal {
        std::vector<std::pair<std::string, std::optional<orderbook::Order>>> previousOrders;
        struct LevelChange { std::string symbol, side; double price; int quantity; bool added; };
        std::vector<LevelChange> levelChanges;
        std::vector<orderbook::Order> poppedHeapEntries;
        std::vector<orderbook::Order> poppedStops;
        long long orderNumber = 0;
        long long tradeNumber = 0;
    };

    SymbolState& stateFor(const std::string& symbol);
    Outcome process(orderbook::Order order, const PersistFn& persist, MatchResult& result, std::string& error);
    /** Match `order` (new or just-activated), apply time in force, rest or close it, persist. */
    Outcome execute(orderbook::Order order, const PersistFn& persist, Journal& journal,
                    MatchResult& result, std::string& error);
    void match(orderbook::Order& incoming, SymbolState& state, Journal& journal, MatchResult& result);
    /** Quantity available to `order` right now at an acceptable price (used by FOK). */
    static int availableQuantity(const orderbook::Order& order, const SymbolState& state);
    static bool isStop(const orderbook::Order& order);
    /** True when the order behaves as a limit order (limit, or an activated stop_limit). */
    static bool isLimitLike(const orderbook::Order& order);
    /** True when the order's remainder is allowed to rest in the book. */
    static bool restsInBook(const orderbook::Order& order);
    void remember(const std::string& orderId, Journal& journal);
    void record(const orderbook::Order& order, MatchResult& result);
    void rollback(const Journal& journal);
    static bool isOpen(const orderbook::Order& order);

    mutable std::recursive_mutex mutex_;
    std::unordered_map<std::string, std::unique_ptr<SymbolState>> states_;
    dsa::HashTable<std::string, orderbook::Order> orders_;
    dsa::Queue<orderbook::Order> incoming_;
    long long orderNumber_ = 0;
    long long tradeNumber_ = 0;
};

}  // namespace matching
