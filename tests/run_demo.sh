#!/bin/sh
# run_demo.sh - guided FleetWatch RT demo (host build).
#
# Scenario: camion-01 reports normally the whole run. camion-02 goes
# silent for 5 s after 4 s (simulated breakdown / coverage loss): the
# daemon must raise its alert, then clear it when the truck comes back.
# Both vehicles run until the script stops them, so the final snapshot
# shows the steady state. This is exactly the flow to record for the
# Devpost video (< 3 min).
#
# Usage: tests/run_demo.sh [bindir]
set -e
cd "$(dirname "$0")/.."
BIN="${1:-build/host}"

rm -f /tmp/fw-demo-daemon.log /tmp/fw-demo-v1.log /tmp/fw-demo-v2.log
"$BIN/fleetwatchd" --status-every-sec 3 > /tmp/fw-demo-daemon.log 2>&1 &
DAEMON_PID=$!
sleep 1

"$BIN/vehicle" --id 1 --name camion-01 --period-ms 500 \
    --deadline-ms 1500 > /tmp/fw-demo-v1.log 2>&1 &
V1_PID=$!
"$BIN/vehicle" --id 2 --name camion-02 --period-ms 500 \
    --deadline-ms 1500 --silent-after-sec 4 --silent-for-sec 5 \
    > /tmp/fw-demo-v2.log 2>&1 &
V2_PID=$!

sleep 7
echo "--- fwstat while camion-02 is silent (expect: id=2 alert=1) ---"
"$BIN/fwstat" || true

sleep 5
echo "--- fwstat after camion-02 returned (expect: both alert=0) ---"
"$BIN/fwstat" || true

kill $V1_PID $V2_PID 2>/dev/null || true
kill $DAEMON_PID 2>/dev/null || true
sleep 1
echo "--- fleetwatchd log ---"
cat /tmp/fw-demo-daemon.log
echo "--- vehicle camion-02 log ---"
cat /tmp/fw-demo-v2.log
