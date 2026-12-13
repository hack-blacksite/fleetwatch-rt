#!/usr/bin/env python3
"""
run_integration.py - FleetWatch RT end-to-end integration test.

Boots the real daemon and two vehicle simulators on the host build and
verifies, against the daemon's own status interface (fwstat):

  1. both vehicles register and stream samples;
  2. a healthy vehicle never alerts;
  3. when vehicle 2 is killed (simulated breakdown), the daemon raises
     its alert within the deadline window and counts missed windows;
  4. jitter reported for the jitter-injected vehicle is non-trivial.

Exits 0 on success, 1 on failure. Prints a transcript suitable for the
evidencia/ folder.
"""
import argparse
import subprocess
import sys
import time

FAILURES = []


def check(cond, label):
    print(("PASS  " if cond else "FAIL  ") + label)
    if not cond:
        FAILURES.append(label)


def fwstat(bindir):
    out = subprocess.run([f"{bindir}/fwstat"], capture_output=True,
                         text=True, timeout=10)
    if out.returncode != 0:
        return None
    rows = {}
    for line in out.stdout.splitlines():
        parts = dict(kv.split("=", 1) for kv in line.split() if "=" in kv)
        if "id" in parts:
            rows[int(parts["id"])] = parts
    return rows


def wait_for(predicate, timeout_s, label):
    deadline = time.time() + timeout_s
    while time.time() < deadline:
        if predicate():
            return True
        time.sleep(0.2)
    print(f"timeout waiting for: {label}")
    return False


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bindir", default="build/host")
    args = ap.parse_args()
    b = args.bindir

    daemon = subprocess.Popen(
        [f"{b}/fleetwatchd", "--status-every-sec", "0"],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    vehicles = []
    try:
        time.sleep(0.5)
        check(daemon.poll() is None, "daemon starts")

        v1 = subprocess.Popen(
            [f"{b}/vehicle", "--id", "1", "--name", "camion-01",
             "--period-ms", "300", "--deadline-ms", "1200"],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        v2 = subprocess.Popen(
            [f"{b}/vehicle", "--id", "2", "--name", "camion-02",
             "--period-ms", "300", "--deadline-ms", "1200",
             "--jitter-ms", "120"],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        vehicles = [v1, v2]

        ok = wait_for(lambda: (lambda r: r is not None and len(r) == 2
                               and int(r[1]["samples"]) >= 3
                               and int(r[2]["samples"]) >= 3)(fwstat(b)),
                      10, "both vehicles streaming")
        check(ok, "both vehicles register and stream samples")

        rows = fwstat(b)
        check(rows is not None and rows[1]["alert"] == "0"
              and rows[2]["alert"] == "0",
              "no alerts while both vehicles are healthy")

        # Jitter is random (+-120 ms uniform): wait for enough samples
        # that the max-jitter statistic is meaningful, then require the
        # jitter-injected vehicle to show clearly more jitter than the
        # clean one (which stays in the hundreds of microseconds).
        ok = wait_for(lambda: (lambda r: r is not None
                               and int(r[2]["samples"]) >= 14)(fwstat(b)),
                      15, "enough jittered samples")
        rows = fwstat(b)
        check(ok and rows is not None
              and int(rows[2]["max_jitter_us"]) > 5000
              and int(rows[2]["max_jitter_us"])
                  > 5 * max(1, int(rows[1]["max_jitter_us"])),
              "jitter tracked for the jitter-injected vehicle "
              f"(v2 max_jitter_us={rows[2]['max_jitter_us'] if rows else '?'}, "
              f"v1 max_jitter_us={rows[1]['max_jitter_us'] if rows else '?'})")

        # Simulate a breakdown: kill vehicle 2.
        v2.kill()
        v2.wait()
        ok = wait_for(lambda: (lambda r: r is not None
                               and r[2]["alert"] == "1")(fwstat(b)),
                      10, "alert for the dead vehicle")
        check(ok, "daemon raises alert after vehicle 2 misses its deadline")

        rows = fwstat(b)
        check(rows is not None and int(rows[2]["missed"]) >= 1,
              "missed deadline windows counted for vehicle 2")
        check(rows is not None and rows[1]["alert"] == "0",
              "healthy vehicle 1 still not alerting")
    finally:
        for v in vehicles:
            if v.poll() is None:
                v.kill()
        daemon.terminate()
        try:
            out, _ = daemon.communicate(timeout=5)
        except subprocess.TimeoutExpired:
            daemon.kill()
            out, _ = daemon.communicate()

    print("--- daemon log ---")
    print(out.strip())
    check("ALERT vehicle 2" in out, "daemon log shows the ALERT line")

    if FAILURES:
        print(f"INTEGRATION: {len(FAILURES)} FAILURE(S)")
        return 1
    print("INTEGRATION: ALL CHECKS PASSED")
    return 0


if __name__ == "__main__":
    sys.exit(main())
