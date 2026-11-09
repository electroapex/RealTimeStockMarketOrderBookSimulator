# Presentation Guide (8–10 minutes)

## 1. One-sentence pitch
A stock exchange in miniature: users place buy/sell orders, a C++ engine matches them with price-time priority, every trade is saved to MySQL atomically, and the React UI updates in real time.

## 2. Slide flow
1. **Problem** – exchanges must match fairly and never lose or duplicate a trade.
2. **Architecture** – React → REST + WebSocket → Crow/C++ → MatchingEngine → MySQL (+ market-data service).
3. **Live demo** – Trade Desk: sell limit 10 @ price P, then buy limit 4 @ P → trade appears, statuses change (partially filled / filled), depth shrinks, toast shows; reload the page: everything is still there (it came from MySQL).
4. **DSA map** (below).
5. **Reliability** – matching result is saved in ONE transaction; on failure the DB rolls back AND the engine undoes the match; the client gets 503, never a fake success.
6. **Real time** – WebSocket events with ids; duplicates dropped; gaps trigger re-sync; automatic reconnect (kill the backend in the demo: "Backend offline" then recovery).
7. **Honest data** – "SIMULATED DATA" label unless a Finnhub key is configured.
8. **Limitations / future** – no accounts, only market/limit orders.

## 3. Where each DSA is used
| DSA | File | What it does in this project |
|---|---|---|
| Heap | `backend/src/dsa/data-structures/heap/Heap.hpp` → `matching/MatchingEngine` | Bid heap (highest price, earliest first) and ask heap (lowest price, earliest first): best order is O(1), insert/remove O(log n) |
| Heap (stops) | `matching/MatchingEngine` → `buyStops` / `sellStops` | Waiting stop orders ordered by trigger price (lowest buy trigger / highest sell trigger first): one O(1) peek per price tick tells whether anything triggers |
| Queue | `.../queue/Queue.hpp` → `MatchingEngine` | Orders are processed strictly in arrival order (fairness) |
| Hash table | `.../hash-table/HashTable.hpp` → `MatchingEngine` | Find an order by id in O(1) for cancel and status |
| BST | `.../bst/BinarySearchTree.hpp` → `orderbook/OrderBook` | Ordered price levels; depth shown best-first; quantity aggregated per price |
| Binary search | `backend/src/dsa/algorithms/searching/binarySearch.hpp` → `MarketDataService::hasInstrument`; `frontend/src/dsa/algorithms/searching/binarySearch.js` → `selectStockBySymbol` | O(log n) symbol validation / lookup |
| Heap (JS) | `frontend/src/dsa/data-structures/heap/Heap.js` → `marketSlice` | Top-5 gainers, losers, most active |

Be upfront: the JS BST/Queue/HashTable exist as a library but are not used by a page; the backend is where all four structures do real work.

## 4. How matching works (explain with an example)
Book: SELL 10 @ 100 (older), SELL 5 @ 100 (newer), SELL 5 @ 101. Incoming BUY 12 @ 100 → trades with the older sell first (10), then 2 of the newer (price-time priority) at the **resting price** 100. The buy is `filled`, the older sell `filled`, the newer sell `partially_filled` (3 left). The SELL @ 101 is untouched because the buy limit is 100.

## 5. Likely examiner questions
- *Why a heap, not a sorted array?* Insert and remove-best are O(log n) instead of O(n) shifts.
- *How is time priority guaranteed?* Each order gets a sequence number; equal prices are ordered by it.
- *What if MySQL fails in the middle of a trade?* Transaction rollback + engine journal rollback; API returns 503; book and DB unchanged (tested).
- *How do you avoid duplicate trades?* Trade id is the primary key; one transaction per match; events published only after commit.
- *How are time zones handled?* UTC in DB (DATETIME(3)), ISO `Z` in JSON, local time only in the browser.
- *Is the price real?* Only if `FINNHUB_API_KEY` is set; otherwise clearly labelled simulated.
- *What happens after a restart?* Open orders and id counters are reloaded from MySQL.
- *Two sources of truth?* No: REST snapshot, then WebSocket events; the backend is the only truth.

## 6a. The advanced features (show these live, ~3 minutes)
1. **Stop / stop-limit**: Trade Desk → Stop → set a sell stop trigger just below the market price. It shows in Open Orders as waiting (Trigger column "…") and is *not* in the order book. When the price reaches it, it activates (✓) and executes. Explain the stop heaps (section 3).
2. **IOC / FOK**: place a FOK for more than the book holds → cancelled, nothing trades; an IOC fills what it can and cancels the rest.
3. **Simulation page**: start the bots (opt-in, labelled BOT) to generate order flow; watch the **candlestick chart** (Trade Desk) and the **cumulative depth chart** (Order Book) fill in.
4. **Price alert**: Watchlist → add an alert near the current price; a notification fires on the next price.
5. **CSV export** on Trade History.
Reliability point: an activation that cannot be saved rolls back like any trade and the stop stays armed; waiting stops survive a restart.

Likely extra questions: *Why not put stops in the book?* They are not liquidity until triggered; a separate heap keeps the book honest. *What triggers a stop?* The market-data price (live or simulated), checked on every price update and when the stop is placed. *Are bots real traders?* No, they are an opt-in random order generator, labelled `source=bot`.

## 6. Extra features worth showing
Analytics page: VWAP, average and largest trade, buyer/seller-initiated split, executed-price chart (all computed from real trades). Market Activity: breadth (advancing/declining). Order Book: imbalance and order flow. Settings: live data-source and connection status.
