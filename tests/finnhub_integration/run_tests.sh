#!/usr/bin/env bash
#
# Run the Finnhub API integration test suite (Linux / macOS).
#
# Usage: ./run_tests.sh [output_dir]
#   output_dir defaults to results/
#
# The API key is read ONLY from FINNHUB_API_KEY in <project root>/.env
# (project root = two levels above this script). No environment-variable
# or other-path fallback.
#
# Outputs:
#   results/finnhub_results.json   (quotes, candles, per-test checks)
#   results/finnhub_results.html   (tables of price/open/high/low/close)
#   results/test_raw_output.txt    (console output)

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
ENV_FILE="$PROJECT_ROOT/.env"
TEST_FILE="$SCRIPT_DIR/finnhub_integration_test.cpp"
OUTPUT_DIR="${1:-$SCRIPT_DIR/results}"

mkdir -p "$OUTPUT_DIR"
OUTPUT_DIR="$(cd "$OUTPUT_DIR" && pwd)"

JSON_OUT="$OUTPUT_DIR/finnhub_results.json"
HTML_OUT="$OUTPUT_DIR/finnhub_results.html"
RAW_OUT="$OUTPUT_DIR/test_raw_output.txt"
BIN_OUT="$OUTPUT_DIR/finnhub_test"

echo "=================================================="
echo " Finnhub API Integration Test Suite"
echo " Project root: $PROJECT_ROOT"
echo " Env file:     $ENV_FILE"
echo " Test file:    $TEST_FILE"
echo " Output dir:   $OUTPUT_DIR"
echo "=================================================="

# --- Check .env (key itself is parsed by the test binary; never printed) ---
if [ ! -f "$ENV_FILE" ]; then
    echo "ERROR: $ENV_FILE not found."
    echo "  Create it with a line:  FINNHUB_API_KEY=your_key"
    exit 2
fi
if ! grep -Eq '^[[:space:]]*(export[[:space:]]+)?FINNHUB_API_KEY[[:space:]]*=' "$ENV_FILE"; then
    echo "ERROR: FINNHUB_API_KEY is not defined in $ENV_FILE"
    exit 2
fi
echo ".env found, FINNHUB_API_KEY entry present."

# --- Compile ---
echo "[1/2] Compiling test..."
if ! g++ -std=c++17 -O2 \
    -I"$PROJECT_ROOT/backend/src" \
    -I"$PROJECT_ROOT/backend/build/_deps/crow-src/include" \
    -I"$PROJECT_ROOT/backend/build/_deps/asio-src/asio/include" \
    "$TEST_FILE" \
    -lcurl -pthread \
    -o "$BIN_OUT"; then
    echo "ERROR: Compilation failed."
    exit 1
fi
echo "Compilation OK."

# --- Run (capture the REAL exit code; do not mask it) ---
echo "[2/2] Running test (makes live Finnhub API calls)..."
cd "$PROJECT_ROOT"
set +e
"$BIN_OUT" "$ENV_FILE" "$OUTPUT_DIR" 2>&1 | tee "$RAW_OUT"
RAW_EXIT=${PIPESTATUS[0]}
set -e

if [ "$RAW_EXIT" -eq 0 ]; then STATUS="passed"; else STATUS="failed"; fi

echo ""
echo "=================================================="
echo " Results:"
echo "  JSON: $JSON_OUT"
echo "  HTML: $HTML_OUT"
echo "  Raw:  $RAW_OUT"
echo " Status: $STATUS (exit code $RAW_EXIT)"
echo "=================================================="

exit "$RAW_EXIT"
