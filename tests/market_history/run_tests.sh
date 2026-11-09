#!/usr/bin/env bash
#
# Run the market history test suite (Linux / macOS).
#
# Usage: ./run_tests.sh [output_dir]
#   output_dir defaults to results/
#
# Outputs:
#   results/market_history_results.json
#   results/market_history_results.html

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
TEST_FILE="$SCRIPT_DIR/market_history_test.cpp"
OUTPUT_DIR="${1:-$SCRIPT_DIR/results}"

mkdir -p "$OUTPUT_DIR"

JSON_OUT="$OUTPUT_DIR/market_history_results.json"
HTML_OUT="$OUTPUT_DIR/market_history_results.html"

echo "=================================================="
echo " Market History Test Suite"
echo " Project root: $PROJECT_ROOT"
echo " Test file:    $TEST_FILE"
echo " Output dir:   $OUTPUT_DIR"
echo "=================================================="

# --- Compile ---
echo "[1/2] Compiling test..."
if ! g++ -std=c++17 -O2 \
    -I"$PROJECT_ROOT/backend/src" \
    -I"$PROJECT_ROOT/backend/build/_deps/crow-src/include" \
    -I"$PROJECT_ROOT/backend/build/_deps/asio-src/asio/include" \
    "$TEST_FILE" \
    "$PROJECT_ROOT/backend/src/market/MarketData.cpp" \
    "$PROJECT_ROOT/backend/src/market/HistoricalDataStore.cpp" \
    "$PROJECT_ROOT/backend/src/market/ReplayEngine.cpp" \
    "$PROJECT_ROOT/backend/src/util/Sha256.cpp" \
    "$PROJECT_ROOT/backend/src/util/TimeUtil.cpp" \
    -pthread \
    -o "$OUTPUT_DIR/market_history_test"; then
    echo "ERROR: Compilation failed."
    exit 1
fi
echo "Compilation OK."

# --- Run ---
echo "[2/2] Running test..."
# Run from project root so relative paths (backend/config/instruments.csv) resolve.
cd "$PROJECT_ROOT"
# Capture the REAL exit code (do not mask it with "|| true").
set +e
"$OUTPUT_DIR/market_history_test" 2>&1 | tee "$OUTPUT_DIR/test_raw_output.txt"
RAW_EXIT=${PIPESTATUS[0]}
set -e

# Build JSON result
if [ "$RAW_EXIT" -eq 0 ]; then
    STATUS="passed"
else
    STATUS="failed"
fi

# JSON-escape (backslash, quote, CR) and HTML-escape the raw output
RAW_CONTENT="$(sed 's/\\/\\\\/g; s/"/\\"/g; s/\r//g; s/\t/\\t/g; s/$/\\n/' "$OUTPUT_DIR/test_raw_output.txt" | tr -d '\n')"
RAW_HTML="$(sed 's/&/\&amp;/g; s/</\&lt;/g; s/>/\&gt;/g' "$OUTPUT_DIR/test_raw_output.txt")"

cat > "$JSON_OUT" <<EOF
{
  "suite": "market_history",
  "status": "$STATUS",
  "exit_code": $RAW_EXIT,
  "test_file": "market_history_test.cpp",
  "generated_at": "$(date -u +"%Y-%m-%dT%H:%M:%SZ")",
  "output": "$RAW_CONTENT"
}
EOF

# Build HTML result
cat > "$HTML_OUT" <<EOF
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>Market History Test Results</title>
<style>
  body { font-family: Arial, Helvetica, sans-serif; margin: 2rem; background: #f5f5f5; }
  h1 { color: #1f3864; }
  .status { font-size: 1.2rem; font-weight: bold; padding: 0.5rem 1rem; border-radius: 4px; display: inline-block; }
  .passed { background: #d4edda; color: #155724; border: 1px solid #c3e6cb; }
  .failed { background: #f8d7da; color: #721c24; border: 1px solid #f5c6cb; }
  pre { background: #fff; border: 1px solid #ccc; padding: 1rem; overflow-x: auto; white-space: pre-wrap; }
  .meta { color: #555; font-size: 0.9rem; margin-bottom: 1rem; }
</style>
</head>
<body>
  <h1>Market History Test Suite</h1>
  <div class="meta">
    <strong>Status:</strong> <span class="status $STATUS">$STATUS (exit code $RAW_EXIT)</span><br>
    <strong>Test file:</strong> market_history_test.cpp<br>
    <strong>Generated at:</strong> $(date -u +"%Y-%m-%dT%H:%M:%SZ")<br>
    <strong>Output dir:</strong> $OUTPUT_DIR
  </div>
  <h2>Raw Output</h2>
  <pre>$RAW_HTML</pre>
</body>
</html>
EOF

echo ""
echo "=================================================="
echo " Results:"
echo "  JSON: $JSON_OUT"
echo "  HTML: $HTML_OUT"
echo "  Raw:  $OUTPUT_DIR/test_raw_output.txt"
echo " Status: $STATUS (exit code $RAW_EXIT)"
echo "=================================================="

exit $RAW_EXIT
