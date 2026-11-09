#!/usr/bin/env bash
#
# Run the ReplayEngine / MarketDataService test suite (Linux / macOS).
# Usage: ./run_tests.sh [output_dir]

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
TEST_FILE="$SCRIPT_DIR/replay_engine_test.cpp"
OUTPUT_DIR="${1:-$SCRIPT_DIR/results}"

mkdir -p "$OUTPUT_DIR"
JSON_OUT="$OUTPUT_DIR/replay_engine_results.json"
HTML_OUT="$OUTPUT_DIR/replay_engine_results.html"

echo "=================================================="
echo " ReplayEngine Test Suite"
echo " Project root: $PROJECT_ROOT"
echo " Output dir:   $OUTPUT_DIR"
echo "=================================================="

echo "[1/2] Compiling test..."
if ! g++ -std=c++17 -O2 \
    -I"$PROJECT_ROOT/backend/src" \
    -I"$PROJECT_ROOT/backend/build/_deps/crow-src/include" \
    -I"$PROJECT_ROOT/backend/build/_deps/asio-src/asio/include" \
    "$TEST_FILE" \
    "$PROJECT_ROOT/backend/src/market/HistoricalDataStore.cpp" \
    "$PROJECT_ROOT/backend/src/market/ReplayEngine.cpp" \
    "$PROJECT_ROOT/backend/src/market/MarketData.cpp" \
    "$PROJECT_ROOT/backend/src/util/Sha256.cpp" \
    "$PROJECT_ROOT/backend/src/util/TimeUtil.cpp" \
    "$PROJECT_ROOT/backend/src/serialization/Json.cpp" \
    -pthread \
    -o "$OUTPUT_DIR/replay_engine_test"; then
    echo "ERROR: Compilation failed."
    exit 1
fi
echo "Compilation OK."

echo "[2/2] Running test..."
cd "$PROJECT_ROOT"
set +e
"$OUTPUT_DIR/replay_engine_test" 2>&1 | tee "$OUTPUT_DIR/test_raw_output.txt"
RAW_EXIT=${PIPESTATUS[0]}
set -e

if [ "$RAW_EXIT" -eq 0 ]; then STATUS="passed"; else STATUS="failed"; fi
RAW_CONTENT="$(sed 's/\\/\\\\/g; s/"/\\"/g; s/\r//g; s/\t/\\t/g; s/$/\\n/' "$OUTPUT_DIR/test_raw_output.txt" | tr -d '\n')"
RAW_HTML="$(sed 's/&/\&amp;/g; s/</\&lt;/g; s/>/\&gt;/g' "$OUTPUT_DIR/test_raw_output.txt")"

cat > "$JSON_OUT" <<EOF
{
  "suite": "replay_engine",
  "status": "$STATUS",
  "exit_code": $RAW_EXIT,
  "test_file": "replay_engine_test.cpp",
  "generated_at": "$(date -u +"%Y-%m-%dT%H:%M:%SZ")",
  "output": "$RAW_CONTENT"
}
EOF

cat > "$HTML_OUT" <<EOF
<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><title>ReplayEngine Test Results</title>
<style>body{font-family:Arial,sans-serif;margin:2rem;background:#f5f5f5}h1{color:#1f3864}.status{font-weight:bold;padding:.5rem 1rem;border-radius:4px;display:inline-block}.passed{background:#d4edda;color:#155724}.failed{background:#f8d7da;color:#721c24}pre{background:#fff;border:1px solid #ccc;padding:1rem;white-space:pre-wrap}</style>
</head><body><h1>ReplayEngine Test Suite</h1>
<p><strong>Status:</strong> <span class="status $STATUS">$STATUS (exit code $RAW_EXIT)</span></p>
<p><strong>Generated at:</strong> $(date -u +"%Y-%m-%dT%H:%M:%SZ")</p>
<h2>Raw Output</h2><pre>$RAW_HTML</pre></body></html>
EOF

echo ""
echo "Status: $STATUS (exit code $RAW_EXIT)"
echo "JSON:   $JSON_OUT"
echo "HTML:   $HTML_OUT"
exit $RAW_EXIT
