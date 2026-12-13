# FleetWatch RT — a real-time fleet telemetry watchdog for QNX 8.0

**QNX Global Hackathon 2026 · Category: Automotive & Mobility**
**Team: HACK-BLACKSITE (GlobalTrackExpress, Panama)**

> Versión en español: [README.es.md](README.es.md)

## The problem

GlobalTrackExpress runs delivery fleets across Panama. Every truck
reports its position on a schedule — until one doesn't. A missed report
can mean a breakdown on the Inter-American Highway, a stolen vehicle, a
dead zone, or a driver in trouble. Today, a human notices the silence
minutes or hours later.

FleetWatch RT makes the silence itself an alarm — in bounded,
deterministic time, on a real-time operating system.

## What it does

Each vehicle unit promises two numbers when it registers: a **reporting
period** (e.g. every 500 ms) and a **hard deadline** (e.g. 1500 ms).
`fleetwatchd` watches every promise:

- A sample arrives on time → the vehicle's jitter statistics update.
- The deadline passes with no sample → an **alert fires the moment the
  deadline expires**, the miss is counted, and the operator sees it.
- The vehicle reports again → the alert clears automatically.

No polling loop, no cron job, no human watching a map. The daemon blocks
on message receive and wakes only for a message or for its watchdog
pulse.

## Why QNX

This is the workload QNX Neutrino was designed for:

- **Native message passing.** Vehicles rendezvous with the daemon via
  `name_attach` / `name_open` and `MsgSend` / `MsgReceive`. IPC is
  synchronous and **priority-inheriting**, so a high-priority vehicle
  message preempts lower-priority work while it is serviced.
- **Pulse-driven watchdog.** The deadline checker is not a sleep loop: a
  POSIX timer armed with `SIGEV_PULSE` delivers a kernel pulse to the
  daemon's own channel every 100 ms. Zero busy-waiting, bounded latency.
- **Resource manager.** The daemon publishes its live status as a file,
  **`/dev/fleetwatch`** — any operator or script can `cat` it. This is
  the classic QNX resource-manager pattern (`resmgr_attach`,
  `iofunc_*`, dispatch loop).
- **Microkernel isolation.** A crashing vehicle client cannot take the
  watchdog down; the daemon only ever sees messages.

## Architecture

```
 vehicle (x N)                fleetwatchd
 +----------------+  MsgSend   +------------------------------+
 | telemetry loop | ---------> | MsgReceive loop              |
 | clock_nanosleep|  register  |  -> fw_rules (watchdog brain)|
 | SCHED_FIFO     |  samples   |  -> pulse tick every 100 ms  |
 +----------------+            |  -> /dev/fleetwatch (resmgr) |
                               +------------------------------+
                                          ^
                               fwstat ----+  (MsgSend query / reply)
```

One transport API (`include/fw_ipc.h`), two backends:

| Backend | File | Used for |
|---|---|---|
| QNX native message passing | `src/fw_ipc_qnx.c` | The real target (QNX 8.0) |
| POSIX message queues | `src/fw_ipc_posix.c` | Host development + automated tests |

Application code (`fleetwatchd.c`, `vehicle.c`, `fwstat.c`) and the
rules engine (`fw_rules.c`) are identical for both. The rules engine is
pure logic with explicit timestamps, so the watchdog behaviour is unit
tested deterministically — no sleeps, no flakiness.

## Repository layout

```
include/   fw_proto.h (wire protocol), fw_rules.h, fw_ipc.h, fw_resmgr.h
src/       fleetwatchd.c, vehicle.c, fwstat.c, fw_rules.c,
           fw_ipc_qnx.c, fw_ipc_posix.c, fw_resmgr_qnx.c
qnx/       Makefile (SDP recursive-make entry), buildfile (mkifs image)
tests/     test_rules.c (unit), run_integration.py (end-to-end),
           run_demo.sh (guided demo)
docs/      CODELAB.md (bonus codelab)
evidencia/ captured test + demo transcripts
```

## Build and run

### Host build (Linux — development and tests)

```sh
make            # builds build/host/{fleetwatchd,vehicle,fwstat}
make test       # 10 unit tests + end-to-end integration test
make check      # -Werror -Wpedantic + ASan/UBSan over the full battery
```

### QNX 8.0 build (the target)

Requirements: **QNX SDP 8.0** from
[QNX Everywhere](https://qnx.software/en/developers/get-started/qnx-everywhere)
(free for non-commercial use), `qcc` on the PATH.

```sh
make qnx                       # aarch64le target
make qnx QNX_ARCH=x86_64       # x86_64 target (QEMU)
# or, inside a QNX workspace:  cd qnx && make
```

Bootable QEMU image fragment: `qnx/buildfile` (mkifs), which installs
the three binaries and starts `fleetwatchd` at boot.

### Run the demo

```sh
# terminal 1
./build/host/fleetwatchd

# terminal 2 — a healthy truck
./build/host/vehicle --id 1 --name camion-01 --period-ms 500 --deadline-ms 1500

# terminal 3 — a truck that goes silent for 5 s (simulated fault)
./build/host/vehicle --id 2 --name camion-02 --period-ms 500 --deadline-ms 1500 \
    --silent-after-sec 4 --silent-for-sec 5

# terminal 4 — status at any time
./build/host/fwstat
# on QNX, equivalently:  cat /dev/fleetwatch
```

Or run the scripted version that the demo video follows:
`tests/run_demo.sh`.

Expected story: `camion-02` misses its deadline → daemon prints
`ALERT vehicle 2 (camion-02) missed its deadline (1500 ms)` → the truck
returns → `vehicle 2 (camion-02) back online, alert cleared`.

## Evidence of QNX use

- `src/fw_ipc_qnx.c` — QNX native IPC: `name_attach`, `name_open`,
  `MsgSend`/`MsgReceive`/`MsgReply`, `SIGEV_PULSE` timer pulses.
- `src/fw_resmgr_qnx.c` — QNX resource manager at `/dev/fleetwatch`
  (`resmgr_attach`, `iofunc_read_verify`, dispatch loop).
- `Makefile` (`qnx` target) and `qnx/Makefile` — build with `qcc`
  (`-Vgcc_ntoaarch64le`, `-Vgcc_ntox86_64`).
- `qnx/buildfile` — mkifs system-image fragment for QEMU.
- Build/run instructions above name the QNX version (SDP 8.0), the
  targets (aarch64le hardware, x86_64 QEMU) and the toolchain (qcc).

The automated battery (10/10 unit tests, 8/8 integration checks) runs
today on the host build; transcripts are in `evidencia/`.

## Roadmap

- TLS/authenticated vehicle identity on the registration message.
- Alert egress: webhook / MQTT bridge so a fleet platform (not just the
  console) receives alerts.
- Persistent alert journal on the target's filesystem.
- GPS geofence rules in the same engine (zone enter/exit events).

## License

MIT — see [LICENSE](LICENSE).

---

Built by **HACK-BLACKSITE**, the engineering team of
[GlobalTrackExpress](https://globaltrackexpress.com) (Panama) —
logistics, GPS tracking and fleet technology, now with a real-time
watchdog that never blinks.
