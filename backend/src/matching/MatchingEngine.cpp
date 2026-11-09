/**
 * @file MatchingEngine.cpp
 *
 * Matching, cancellation, rollback and recovery.
 */

#include "matching/MatchingEngine.hpp"

#include "util/TimeUtil.hpp"

#include <algorithm>

namespace matching {

namespace {

/** Bid priority: higher price first, then earlier arrival. */
bool bidFirst(const orderbook::Order& a, const orderbook::Order& b) {
    if (a.price != b.price) return a.price > b.price;
    return a.sequence < b.sequence;
}

/** Ask priority: lower price first, then earlier arrival. */
bool askFirst(const orderbook::Order& a, const orderbook::Order& b) {
    if (a.price != b.price) return a.price < b.price;
    return a.sequence < b.sequence;
}

/** Buy stops: lowest trigger first (it is reached first by a rising price), then earliest. */
bool buyStopFirst(const orderbook::Order& a, const orderbook::Order& b) {
    if (a.triggerPrice != b.triggerPrice) return a.triggerPrice < b.triggerPrice;
    return a.sequence < b.sequence;
}

/** Sell stops: highest trigger first (it is reached first by a falling price), then earliest. */
bool sellStopFirst(const orderbook::Order& a, const orderbook::Order& b) {
    if (a.triggerPrice != b.triggerPrice) return a.triggerPrice > b.triggerPrice;
    return a.sequence < b.sequence;
}

}  // namespace

MatchingEngine::SymbolState::SymbolState(const std::string& symbol)
    : levels(symbol), bids(bidFirst), asks(askFirst), buyStops(buyStopFirst), sellStops(sellStopFirst) {}

bool MatchingEngine::isStop(const orderbook::Order& order) {
    return order.type == "stop" || order.type == "stop_limit";
}

bool MatchingEngine::isLimitLike(const orderbook::Order& order) {
    return order.type == "limit" || order.type == "stop_limit";
}

bool MatchingEngine::restsInBook(const orderbook::Order& order) {
    return isLimitLike(order) && (!isStop(order) || order.triggered);
}

MatchingEngine::MatchingEngine() = default;

void MatchingEngine::setSequences(long long lastOrderNumber, long long lastTradeNumber) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    orderNumber_ = lastOrderNumber;
    tradeNumber_ = lastTradeNumber;
}

MatchingEngine::SymbolState& MatchingEngine::stateFor(const std::string& symbol) {
    auto it = states_.find(symbol);
    if (it == states_.end()) {
        it = states_.emplace(symbol, std::make_unique<SymbolState>(symbol)).first;
    }
    return *it->second;
}

bool MatchingEngine::isOpen(const orderbook::Order& order) {
    return (order.status == "pending" || order.status == "partially_filled") &&
           order.filled < order.quantity;
}

void MatchingEngine::remember(const std::string& orderId, Journal& journal) {
    for (const auto& entry : journal.previousOrders) {
        if (entry.first == orderId) return;  // keep only the first (oldest) pre-image
    }
    journal.previousOrders.emplace_back(orderId, orders_.get(orderId));
}

void MatchingEngine::record(const orderbook::Order& order, MatchResult& result) {
    for (auto& existing : result.changed) {
        if (existing.id == order.id) {
            existing = order;
            return;
        }
    }
    result.changed.push_back(order);
}

Outcome MatchingEngine::submitOrder(orderbook::Order order, const PersistFn& persist,
                                    MatchResult& result, std::string& error) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    // Every order passes through the FIFO arrival queue and is matched strictly
    // in arrival order; the mutex guarantees the queue holds one order here.
    incoming_.enqueue(order);
    return process(incoming_.dequeue(), persist, result, error);
}

Outcome MatchingEngine::process(orderbook::Order order, const PersistFn& persist,
                                MatchResult& result, std::string& error) {
    Journal journal;
    journal.orderNumber = orderNumber_;
    journal.tradeNumber = tradeNumber_;
    result = MatchResult();

    long long now = util::nowMs();
    order.sequence = ++orderNumber_;
    order.id = "ORD-" + std::to_string(order.sequence);
    order.placedAtMs = now;
    order.updatedAtMs = now;
    order.filled = 0;
    order.executedValue = 0.0;
    order.status = "pending";
    order.triggered = false;

    remember(order.id, journal);  // no pre-image: rollback will erase it
    orders_.set(order.id, order);

    if (isStop(order)) {
        // A stop order does not touch the book: it waits in a stop heap for its trigger.
        SymbolState& state = stateFor(order.symbol);
        (order.side == "buy" ? state.buyStops : state.sellStops).insert(order);
        record(order, result);
        result.order = order;
        if (persist && !persist(result, error)) {
            rollback(journal);
            result = MatchResult();
            return Outcome::PersistFailed;
        }
        return Outcome::Ok;
    }
    return execute(order, persist, journal, result, error);
}

Outcome MatchingEngine::execute(orderbook::Order order, const PersistFn& persist, Journal& journal,
                                MatchResult& result, std::string& error) {
    long long now = util::nowMs();
    SymbolState& state = stateFor(order.symbol);

    if (order.timeInForce == "FOK" && availableQuantity(order, state) < order.quantity) {
        // Fill-or-kill: the whole quantity is not available right now, so nothing trades.
        order.status = "cancelled";
    } else {
        match(order, state, journal, result);
        if (order.filled == order.quantity) {
            order.status = "filled";
        } else if (restsInBook(order) && order.timeInForce == "GTC") {
            // The unfilled remainder rests in the book.
            state.levels.addResting(order);
            journal.levelChanges.push_back({order.symbol, order.side, order.price, order.quantity - order.filled, true});
            (order.side == "buy" ? state.bids : state.asks).insert(order);
            order.status = order.filled > 0 ? "partially_filled" : "pending";
        } else {
            // Market orders and IOC/FOK remainders never rest: the rest is cancelled
            // (the filled quantity is kept).
            order.status = "cancelled";
        }
    }
    order.updatedAtMs = now;
    orders_.set(order.id, order);
    record(order, result);
    result.order = order;

    if (persist && !persist(result, error)) {
        rollback(journal);
        result = MatchResult();
        return Outcome::PersistFailed;
    }
    return Outcome::Ok;
}

int MatchingEngine::availableQuantity(const orderbook::Order& order, const SymbolState& state) {
    const bool isBuy = order.side == "buy";
    auto levels = isBuy ? state.levels.askLevels() : state.levels.bidLevels();  // best-first
    int total = 0;
    for (const auto& level : levels) {
        if (isLimitLike(order)) {
            bool acceptable = isBuy ? level.first <= order.price : level.first >= order.price;
            if (!acceptable) break;
        }
        total += level.second;
        if (total >= order.quantity) break;
    }
    return total;
}

Outcome MatchingEngine::activateStop(const std::string& symbol, double price, const PersistFn& persist,
                                     MatchResult& result, std::string& error) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    result = MatchResult();
    SymbolState& state = stateFor(symbol);
    Journal journal;
    journal.orderNumber = orderNumber_;
    journal.tradeNumber = tradeNumber_;

    // Check both buy and sell stop heaps. A buy stop activates when market price
    // reaches or exceeds its trigger; a sell stop when price falls to or below.
    for (int pass = 0; pass < 2; ++pass) {
        const bool buySide = pass == 0;
        auto& heap = buySide ? state.buyStops : state.sellStops;
        while (!heap.empty()) {
            orderbook::Order top = heap.peek();
            auto current = orders_.get(top.id);
            // Lazy deletion: cancelled, already-activated or rolled-back stops are dropped.
            if (!current.has_value() || !isStop(*current) || current->triggered || !isOpen(*current)) {
                heap.remove();
                continue;
            }
            bool reached = buySide ? price >= current->triggerPrice : price <= current->triggerPrice;
            if (!reached) break;  // best-ranked stop not reached; no deeper one can be

            heap.remove();
            journal.poppedStops.push_back(*current);
            orderbook::Order order = *current;
            remember(order.id, journal);
            order.triggered = true;
            Outcome outcome = execute(order, persist, journal, result, error);
            return outcome;
        }
    }
    return Outcome::NotFound;
}

/** Match an incoming order against resting orders per price-time priority.
     *
     * Equal-price orders are matched by arrival sequence (FIFO). Limit orders
     * only trade at prices within their limit; market orders take the best
     * available price. The journal records every change so a failed persist
     * can roll back both engine state and database.
     */
void MatchingEngine::match(orderbook::Order& incoming, SymbolState& state, Journal& journal,
                           MatchResult& result) {
    const bool isBuy = incoming.side == "buy";
    auto& opposite = isBuy ? state.asks : state.bids;
    const std::string oppositeSide = isBuy ? "sell" : "buy";

    while (incoming.filled < incoming.quantity && !opposite.empty()) {
        orderbook::Order top = opposite.peek();
        auto current = orders_.get(top.id);

        // Lazy deletion: cancelled/filled orders stay in the heap until they surface.
        if (!current.has_value() || !isOpen(*current)) {
            journal.poppedHeapEntries.push_back(top);
            opposite.remove();
            continue;
        }
        // Limit orders only trade at an acceptable price; market orders take any price.
        if (isLimitLike(incoming)) {
            bool acceptable = isBuy ? current->price <= incoming.price : current->price >= incoming.price;
            if (!acceptable) break;
        }

        orderbook::Order resting = *current;
        int fill = std::min(incoming.quantity - incoming.filled, resting.quantity - resting.filled);
        long long now = util::nowMs();
        double value = resting.price * fill;

        remember(resting.id, journal);
        resting.filled += fill;
        resting.executedValue += value;
        resting.updatedAtMs = now;
        resting.status = resting.filled == resting.quantity ? "filled" : "partially_filled";
        orders_.set(resting.id, resting);
        record(resting, result);

        state.levels.removeQuantity(oppositeSide, resting.price, fill);
        journal.levelChanges.push_back({resting.symbol, oppositeSide, resting.price, fill, false});

        incoming.filled += fill;
        incoming.executedValue += value;

        orderbook::Trade trade;
        trade.sequence = ++tradeNumber_;
        trade.id = "TRD-" + std::to_string(trade.sequence);
        trade.symbol = incoming.symbol;
        trade.price = resting.price;  // price improvement goes to the taker
        trade.quantity = fill;
        trade.buyerOrderId = isBuy ? incoming.id : resting.id;
        trade.sellerOrderId = isBuy ? resting.id : incoming.id;
        trade.takerSide = incoming.side;
        trade.executedAtMs = now;
        result.trades.push_back(trade);
    }
}

Outcome MatchingEngine::cancelOrder(const std::string& orderId, const PersistFn& persist,
                                    MatchResult& result, std::string& error) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    result = MatchResult();
    auto current = orders_.get(orderId);
    if (!current.has_value()) return Outcome::NotFound;
    if (!isOpen(*current)) {
        error = "order is already " + current->status;
        return Outcome::Rejected;
    }

    Journal journal;
    journal.orderNumber = orderNumber_;
    journal.tradeNumber = tradeNumber_;
    remember(orderId, journal);

    orderbook::Order order = *current;
    SymbolState& state = stateFor(order.symbol);
    int remaining = order.quantity - order.filled;
    if (restsInBook(order)) {  // a waiting stop order is not in the book
        state.levels.removeQuantity(order.side, order.price, remaining);
        journal.levelChanges.push_back({order.symbol, order.side, order.price, remaining, false});
    }

    order.status = "cancelled";
    order.updatedAtMs = util::nowMs();
    orders_.set(order.id, order);  // the heap entry is now stale and is dropped lazily
    record(order, result);
    result.order = order;

    if (persist && !persist(result, error)) {
        rollback(journal);
        result = MatchResult();
        return Outcome::PersistFailed;
    }
    return Outcome::Ok;
}

void MatchingEngine::rollback(const Journal& journal) {
    for (auto it = journal.levelChanges.rbegin(); it != journal.levelChanges.rend(); ++it) {
        SymbolState& state = stateFor(it->symbol);
        if (it->added) {
            state.levels.removeQuantity(it->side, it->price, it->quantity);
        } else {
            state.levels.addQuantity(it->side, it->price, it->quantity);
        }
    }
    for (const auto& entry : journal.previousOrders) {
        if (entry.second.has_value()) {
            orders_.set(entry.first, *entry.second);
        } else {
            orders_.erase(entry.first);  // heap entries of an erased order are stale
        }
    }
    // Heap entries popped as "stale" during matching may belong to orders that
    // were only filled by the operation being undone: put those back.
    for (const auto& popped : journal.poppedHeapEntries) {
        auto restored = orders_.get(popped.id);
        if (restored.has_value() && isOpen(*restored)) {
            SymbolState& state = stateFor(popped.symbol);
            (popped.side == "buy" ? state.bids : state.asks).insert(popped);
        }
    }
    // A stop popped for activation goes back into its heap if it is a waiting stop again.
    for (const auto& popped : journal.poppedStops) {
        auto restored = orders_.get(popped.id);
        if (restored.has_value() && isStop(*restored) && !restored->triggered && isOpen(*restored)) {
            SymbolState& state = stateFor(popped.symbol);
            (popped.side == "buy" ? state.buyStops : state.sellStops).insert(popped);
        }
    }
    orderNumber_ = journal.orderNumber;
    tradeNumber_ = journal.tradeNumber;
}

std::optional<orderbook::Order> MatchingEngine::getOrder(const std::string& orderId) const {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    return orders_.get(orderId);
}

BookSnapshot MatchingEngine::snapshot(const std::string& symbol) const {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    BookSnapshot snap;
    snap.symbol = symbol;
    auto it = states_.find(symbol);
    if (it != states_.end()) {
        snap.bids = it->second->levels.bidLevels();
        snap.asks = it->second->levels.askLevels();
    }
    return snap;
}

std::vector<orderbook::Order> MatchingEngine::openOrders() const {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    std::vector<orderbook::Order> result;
    for (const auto& entry : orders_.entries()) {
        if (isOpen(entry.second)) result.push_back(entry.second);
    }
    std::sort(result.begin(), result.end(),
              [](const orderbook::Order& a, const orderbook::Order& b) { return a.sequence < b.sequence; });
    return result;
}

void MatchingEngine::recoverOrder(const orderbook::Order& order) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (!isOpen(order) || orders_.has(order.id)) return;
    orders_.set(order.id, order);
    SymbolState& state = stateFor(order.symbol);
    if (isStop(order) && !order.triggered) {
        (order.side == "buy" ? state.buyStops : state.sellStops).insert(order);
    } else if (restsInBook(order)) {
        state.levels.addResting(order);
        (order.side == "buy" ? state.bids : state.asks).insert(order);
    }
}

}  // namespace matching
