# Historical Market Data Ingestion

A standalone Python 3 utility that downloads official one-minute OHLCV history
for the simulator's instruments, validates it, and stores it as CSV plus a
manifest under `backend/data/historical/`.

This is **Phase 2** of the historical-data work. The utility is independent of
the C++ backend at runtime. The replay engine that will consume these files is
a later phase; nothing in the backend reads this directory yet.

## Providers and assets

| Asset | Provider | Dataset symbol | Quote asset | Default |
| --- | --- | --- | --- | --- |
| Bitcoin | Binance Data Collection | `BTCUSDT` | USDT | enabled |
| Ethereum | Binance Data Collection | `ETHUSDT` | USDT | enabled |
| Apple | Polygon.io | `AAPL` | USD | enabled |
| Alphabet | Polygon.io | `GOOGL` | USD | enabled |
| Other equities | Polygon.io | MSFT, AMZN, TSLA, NVDA, META, JPM, V, MA, JNJ, UNH, WMT, PG, HD | USD | disabled |

Crypto pairs are **USDT-quoted**, not USD-quoted. The instrument display name
keeps the pair visible (`Bitcoin (BTC/USDT)`), and the manifest records both the
Binance dataset symbol and the simulator instrument symbol.

Binance archives come only from the official bucket:

```text
https://data.binance.vision/data/spot/monthly/klines/BTCUSDT/1m/BTCUSDT-1m-2024-01.zip
https://data.binance.vision/data/spot/daily/klines/BTCUSDT/1m/BTCUSDT-1m-2024-01-15.zip
```

Each archive is verified against its published `.CHECKSUM` before it is cached
or parsed. No scraping and no unofficial endpoints are used.

Polygon data comes from the official aggregates endpoint:

```text
GET https://api.polygon.io/v2/aggs/ticker/AAPL/range/1/minute/{from}/{to}
```

## Requirements

- Python 3.10 or newer.
- No third-party packages. `requirements.txt` intentionally lists none; the
  utility uses `urllib`, `csv`, `zipfile`, `hashlib`, `json`, `argparse`,
  `datetime` and `pathlib` only.

## Credentials

Polygon requires an API key in the environment:

```bash
export POLYGON_API_KEY="your-key"
```

The utility does **not** read `.env` and never writes the key to `config.json`,
the manifest or any dataset. Do not commit `.env` files.

Binance Vision needs no key.

If `POLYGON_API_KEY` is missing, equity ingestion is reported as **skipped** and
existing equity datasets are left untouched. Crypto ingestion still runs.

## Commands

Run from the repository root:

```bash
python3 market_data_ingestion/fetch_historical_data.py --all
python3 market_data_ingestion/fetch_historical_data.py --symbol BTCUSDT
python3 market_data_ingestion/fetch_historical_data.py --symbol AAPL --symbol GOOGL
python3 market_data_ingestion/fetch_historical_data.py --status
```

- `--all` (or no selection) fetches every asset with `"enabled": true`.
- `--symbol` is repeatable and selects exact config keys.
- `--status` prints local coverage and manifest consistency without any network
  request.
- `--config PATH` points at a different configuration file.

Exit codes: `0` when every selected asset succeeded or was skipped for missing
credentials, `1` when at least one asset failed, `2` for configuration or usage
errors.

## Output format

One file per asset:

```text
backend/data/historical/
  BTCUSDT_1m.csv
  ETHUSDT_1m.csv
  AAPL_1m.csv
  GOOGL_1m.csv
  manifest.json
  .cache/binance-vision/     verified Binance archives (optional cache)
```

CSV header, exactly:

```csv
timestamp_ms,open,high,low,close,volume
1704067200000,42283.10,42310.55,42250.00,42301.20,152.341
```

- `timestamp_ms` is UTC Unix epoch milliseconds.
- Rows are sorted ascending.
- Duplicate timestamps are removed (the newest validated provider value wins).
- Values keep full provider precision; there are no provider-specific columns.
- One-minute bars are the only stored timeframe. Other intervals are a future
  backend responsibility.

Manifest:

```json
{
  "version": 1,
  "generatedAtMs": 0,
  "symbols": {
    "BTCUSDT": {
      "provider": "binance-vision",
      "datasetSymbol": "BTCUSDT",
      "instrumentSymbol": "BTC",
      "quoteAsset": "USDT",
      "interval": "1m",
      "fromMs": 0,
      "toMs": 0,
      "rows": 0,
      "sha256": "",
      "license": "CC BY-NC-SA 4.0 (Binance Vision Dataset Terms); non-commercial, no redistribution",
      "updatedAtMs": 0
    }
  }
}
```

`sha256` is the checksum of the normalized CSV, not of the provider archive.
The manifest is written through a temporary file and atomic replacement, and
only after the CSV it describes has been persisted.

## Incremental behaviour

Each asset is handled independently, so different assets may end at different
timestamps (stocks stop at the last market session; crypto runs to yesterday).

For every asset the utility:

1. Reads the existing CSV and finds its latest timestamp.
2. Computes the one-year cutoff in UTC.
3. Starts the request at `max(cutoff, latest - overlap)`; `overlapMinutes`
   defaults to 5 so provider corrections to recent candles are picked up.
4. Downloads only the missing monthly or daily archives (or Polygon pages).
5. Validates every returned row.
6. Merges by timestamp, with the new provider value winning on overlap.
7. Sorts and removes rows outside the one-year window.
8. Writes the CSV atomically.
9. Updates the manifest only after the write succeeded.

Running the command twice therefore does not duplicate records. Binance
archives already downloaded and checksum-verified in `.cache/` are reused
without another network download.

## One-year window

The cutoff is a **calendar year** (`now.replace(year=now.year - 1)`), not a
fixed 365-day offset. February 29 falls back to February 28 when the previous
year is not a leap year. The cutoff is applied to each asset independently and
to every merge.

At provider granularity, Binance monthly archives are only used when the whole
month lies inside the window; a boundary month uses daily archives from the
cutoff day. Polygon's date-based range can include one extra calendar day at
the start; those rows are discarded during the merge.

## Validation

Every row must satisfy:

```text
6 fields
timestamp_ms > 0
open, high, low, close > 0 and finite
volume >= 0 and finite
high >= open
high >= close
high >= low
low <= open
low <= close
```

Invalid rows are rejected and reported (the first 20 reasons are printed; the
total is always counted). Duplicate timestamps inside one provider batch are
collapsed to the last occurrence and counted. Nothing malformed is written.

Per-run output reports: received, valid, rejected, duplicates removed, new or
updated rows, total rows, final coverage and success/skip/failure.

## Failure handling

- A missing Binance archive (for example a holiday or a day not yet published)
  is counted as skipped, not fatal.
- A checksum mismatch fails that asset and leaves the existing dataset intact.
- A Polygon 401/403 fails with a message naming `POLYGON_API_KEY` and the plan;
  a missing key is reported as skipped.
- An invalid existing CSV aborts that asset instead of overwriting it.
- A failure in one asset does not modify another asset's CSV or manifest entry.

No simulated values are ever written into a historical dataset.

## Configuration

`config.json` controls:

| Key | Meaning |
| --- | --- |
| `interval` | must be `1m` |
| `maxHistoryYears` | must not exceed `1` |
| `overlapMinutes` | re-fetch window for provider corrections |
| `outputDir` | dataset directory (relative paths resolve from the repo root) |
| `providers` | provider base URL and limits |
| `assets` | provider, dataset symbol, instrument symbol, quote asset, license, enabled |

Provider settings:

- `binance-vision`: `baseUrl`, `market` (`spot`), `keepArchives` (cache flag).
- `polygon`: `baseUrl`, `apiKeyEnv`, `requestsPerMinute` (default 5), and an
  optional `requestDelaySeconds` override for tests.

## Licensing

- **Binance Vision:** governed by the Vision Dataset Terms and published under
  CC BY-NC-SA 4.0. Academic/non-commercial use only; public redistribution of
  the raw data is not permitted.
- **Polygon.io:** the free Stocks Basic tier is for individual, personal,
  non-commercial use. Redistribution requires a business agreement.

`backend/data/historical/` is therefore gitignored. Commit the utility,
configuration, documentation and the manifest **schema**, not the vendor data.

## Tests

The suite uses local fixtures and mocked provider functions only. It never
contacts Binance, Polygon or any other service.

```bash
cd market_data_ingestion
python3 -m unittest discover -s tests -v
```

Covered: CSV normalization, Binance archive parsing and checksum verification,
Polygon response normalization and pagination, incremental start calculation,
calendar-year cutoff (including leap day), duplicate removal, OHLC validation,
manifest generation, atomic replacement, missing credentials, interrupted
downloads, preserving an existing dataset after a provider failure, and running
the ingestion twice without duplicating records.

## Known limitations

- Polygon endpoint access and account entitlements cannot be verified without a
  live request. If the plan rejects the aggregates request, the utility reports
  the HTTP error and leaves equity datasets untouched.
- Binance daily archives are requested through yesterday; today's incomplete
  file is not used.
- The utility does not download a full year during automated tests.
