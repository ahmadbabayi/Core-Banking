#!/usr/bin/env bash
#
# Isolated regression check for the HTTP raw-data logging removal.
#
# It does NOT start the server, does NOT connect to the database and does NOT
# send business writes. It only sends requests to an unknown route (which the
# router answers with 404 ROUTE_NOT_FOUND) and inspects an already-captured
# server log file.
#
# Usage:
#   tools/http_log_regression_test.sh --base-url http://localhost:8080 --log-file /path/to/server.log
#
# Preconditions (enforced only as far as a log file allows):
#   - --log-file must be a log dedicated to the same isolated server instance
#     under test, with no concurrent traffic. The event-count checks below can
#     detect an empty, stale, replaced or clearly unrelated log, but they do
#     NOT prove which server produced the events and do NOT make a shared log
#     safe to use. A dedicated log and an idle server are the caller's
#     responsibility.
#
# False-pass guards:
#   - The control response must be HTTP 404 whose JSON error code is
#     ROUTE_NOT_FOUND.
#   - The log file must not be replaced (same device/inode) and must not shrink
#     during the run.
#   - The appended log segment must contain exactly four expected
#     "HTTP response status:" events and exactly four of them must be
#     "404 Not Found" (one per request). Extra events fail the run because they
#     indicate concurrent or unrelated traffic.
#   - All content checks are applied to the appended region only, so stale
#     content cannot vouch for this run.
#
# Request-line coverage is LIMITED regression coverage, reported separately:
#   - The synthetic header/query/body markers do NOT prove that raw method and
#     HTTP-version values from the request line are unlogged.
#   - The script looks for the known probe request line
#     "POST /api/v1/__log_probe__ ... HTTP/x" even when the logger prefixes or
#     quotes it, and separately for the removed raw-data log labels.
#   - Passing these checks does NOT rule out every possible way of logging
#     method or version values.
#
# Exit code 0 means: the control 404/ROUTE_NOT_FOUND held, the log was not
# replaced or shrunk, exactly four 404 response events were appended, no
# synthetic marker leaked, and neither the known probe request line nor a
# removed raw-data label appeared.

set -euo pipefail

BASE_URL=""
LOG_FILE=""
SETTLE_SECONDS=1

usage() {
    echo "usage: $0 --base-url <url> --log-file <path> [--settle-seconds <n>]" >&2
}

while [ "$#" -gt 0 ]; do
    case "$1" in
        --base-url)
            BASE_URL="${2:-}"
            shift 2
            ;;
        --log-file)
            LOG_FILE="${2:-}"
            shift 2
            ;;
        --settle-seconds)
            SETTLE_SECONDS="${2:-}"
            shift 2
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            echo "unknown argument: $1" >&2
            usage
            exit 2
            ;;
    esac
done

if [ -z "$BASE_URL" ] || [ -z "$LOG_FILE" ]; then
    usage
    exit 2
fi

if [ ! -f "$LOG_FILE" ]; then
    echo "FAIL: log file not found: $LOG_FILE" >&2
    exit 2
fi

if ! [[ "$SETTLE_SECONDS" =~ ^[0-9]+$ ]]; then
    echo "FAIL: --settle-seconds must be a non-negative integer" >&2
    exit 2
fi

# Completely synthetic markers. They must never appear in the server log.
HDR_MARKER="CB_LOG_MARKER_HDR_7f3a"
QRY_MARKER="CB_LOG_MARKER_QRY_7f3a"
BODY_MARKER="CB_LOG_MARKER_BODY_7f3a"

PROBE_PATH="/api/v1/__log_probe__"
EXPECTED_REQUESTS=4

WORK_DIR="$(mktemp -d "${TMPDIR:-/tmp}/http_log_regression.XXXXXX")"
trap 'rm -rf "$WORK_DIR"' EXIT

failures=0

fail() {
    echo "FAIL: $*" >&2
    failures=$((failures + 1))
}

count_matches() {
    # $1 = fixed string, $2 = file. Prints a count, never a non-zero exit.
    grep -Fc "$1" "$2" 2>/dev/null || true
}

BASELINE_INODE="$(stat -c '%d:%i' "$LOG_FILE")"
BASELINE_SIZE="$(stat -c '%s' "$LOG_FILE")"

request() {
    # $1 = output body file, $2 = curl URL, remaining args = extra curl args
    local out="$1"
    local url="$2"
    shift 2
    curl -sS -o "$out" -w '%{http_code}' \
        -X POST "$url" \
        -H 'Content-Type: application/json' \
        "$@"
}

echo "control request (no markers)"
CONTROL_STATUS="$(request "$WORK_DIR/control.body" "$BASE_URL$PROBE_PATH" --data '{}')"

echo "header-marker request"
HEADER_STATUS="$(request "$WORK_DIR/header.body" "$BASE_URL$PROBE_PATH" \
    -H "X-Probe-Marker: $HDR_MARKER" --data '{}')"

echo "query-marker request"
QUERY_STATUS="$(request "$WORK_DIR/query.body" "$BASE_URL$PROBE_PATH?probe=$QRY_MARKER" \
    --data '{}')"

echo "body-marker request"
BODY_STATUS="$(request "$WORK_DIR/body.body" "$BASE_URL$PROBE_PATH" \
    --data "{\"probe\":\"$BODY_MARKER\"}")"

# 1) The control must be the expected unknown-route response, checked against
#    the real ApiResponse error JSON shape.
if [ "$CONTROL_STATUS" != "404" ]; then
    fail "control response status is '$CONTROL_STATUS', expected 404"
fi

if ! grep -Fq '"success":false' "$WORK_DIR/control.body"; then
    fail "control response is not an ApiResponse error (missing \"success\":false)"
fi

if ! grep -Fq '"code":"ROUTE_NOT_FOUND"' "$WORK_DIR/control.body"; then
    fail "control response error code is not ROUTE_NOT_FOUND"
fi

# 2) Response must be unchanged (status + body) for every marker variant.
check_variant() {
    local name="$1"
    local status="$2"

    if [ "$CONTROL_STATUS" != "$status" ]; then
        fail "$name response status differs from control"
    fi

    if ! cmp -s "$WORK_DIR/control.body" "$WORK_DIR/$name.body"; then
        fail "$name response body differs from control"
    fi
}

check_variant header "$HEADER_STATUS"
check_variant query "$QUERY_STATUS"
check_variant body "$BODY_STATUS"

# Give the server a moment to flush its log before scanning.
sleep "$SETTLE_SECONDS"

# 3) The dedicated log must be the same file and must not have shrunk.
CURRENT_INODE="$(stat -c '%d:%i' "$LOG_FILE")"
CURRENT_SIZE="$(stat -c '%s' "$LOG_FILE")"

APPENDED_FILE="$WORK_DIR/appended.log"
: > "$APPENDED_FILE"

if [ "$CURRENT_INODE" != "$BASELINE_INODE" ]; then
    fail "log file was replaced during the run (device/inode changed)"
elif [ "$CURRENT_SIZE" -lt "$BASELINE_SIZE" ]; then
    fail "log file shrank during the run"
else
    tail -c +"$((BASELINE_SIZE + 1))" "$LOG_FILE" > "$APPENDED_FILE"
fi

if [ ! -s "$APPENDED_FILE" ]; then
    fail "no new log content was appended during this run"
fi

# 4) Exactly four expected 404 response events must appear in the appended
#    segment. This catches empty/stale/unrelated logs and extra concurrent
#    traffic, but it does not by itself prove which server produced the events.
STATUS_EVENTS="$(count_matches 'HTTP response status:' "$APPENDED_FILE")"
NOT_FOUND_EVENTS="$(count_matches 'HTTP response status: "404 Not Found"' "$APPENDED_FILE")"

if [ "$STATUS_EVENTS" -ne "$EXPECTED_REQUESTS" ]; then
    fail "expected exactly $EXPECTED_REQUESTS 'HTTP response status:' events in the appended log, saw $STATUS_EVENTS (stale/shared log or concurrent traffic?)"
fi

if [ "$NOT_FOUND_EVENTS" -ne "$EXPECTED_REQUESTS" ]; then
    fail "expected exactly $EXPECTED_REQUESTS 404 response events in the appended log, saw $NOT_FOUND_EVENTS"
fi

# 5) None of the fabricated markers may appear in content produced by this run.
for marker in "$HDR_MARKER" "$QRY_MARKER" "$BODY_MARKER"; do
    if grep -Fq "$marker" "$APPENDED_FILE"; then
        fail "fabricated marker leaked into log: $marker"
    fi
done

# 6) LIMITED request-line regression coverage, reported separately.
#    The known probe request line must not appear even if the logger prefixes
#    or quotes it. This does not rule out every method/version logging path.
PROBE_LINE_FAILURES=0
LABEL_FAILURES=0

# No start anchor, so a quoted/prefixed line such as
#   "HTTP request line: \"POST /api/v1/__log_probe__ HTTP/1.1\""
# still matches. The query variant is covered by [^[:space:]]* after the path.
if grep -Eq 'POST[[:space:]]+/api/v1/__log_probe__[^[:space:]]*[[:space:]]+HTTP/[0-9]' "$APPENDED_FILE"; then
    echo "FAIL: known probe request line found in appended log" >&2
    PROBE_LINE_FAILURES=$((PROBE_LINE_FAILURES + 1))
fi

if [ "$PROBE_LINE_FAILURES" -ne 0 ]; then
    echo "probe request-line coverage: FAILED (limited regression check)" >&2
else
    echo "probe request-line coverage: PASSED (limited regression check; does not rule out all method/version logging)"
fi

# Removed raw-data log labels, reported separately from the probe-line check.
REMOVED_LABELS=(
    'HTTP header:'
    'HTTP request line:'
    'HTTP target:'
    'HTTP path:'
    'HTTP query:'
    'HTTP request body:'
    'HTTP response body:'
    'HTTP method:'
    'HTTP version:'
)

for label in "${REMOVED_LABELS[@]}"; do
    if grep -Fq "$label" "$APPENDED_FILE"; then
        echo "FAIL: removed raw-data log label reappeared: $label" >&2
        LABEL_FAILURES=$((LABEL_FAILURES + 1))
    fi
done

if [ "$LABEL_FAILURES" -ne 0 ]; then
    echo "removed-label coverage: FAILED ($LABEL_FAILURES label(s))" >&2
else
    echo "removed-label coverage: PASSED (no known removed raw-data labels)"
fi

failures=$((failures + PROBE_LINE_FAILURES + LABEL_FAILURES))

if [ "$failures" -ne 0 ]; then
    echo "RESULT: FAILED ($failures check(s))" >&2
    exit 1
fi

echo "RESULT: PASSED (control 404/ROUTE_NOT_FOUND, $NOT_FOUND_EVENTS 404 events, no marker/request-line leak)"
