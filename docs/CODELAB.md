# Codelab: Build a pulse-driven watchdog daemon on QNX 8.0

**Bonus category: Best Codelab / Tutorial — QNX Global Hackathon 2026**
**Author: HACK-BLACKSITE (GlobalTrackExpress)**

In this codelab you will build the heart of FleetWatch RT: a daemon
that waits for messages from vehicle clients and raises an alert when a
client misses its deadline — without ever polling. You will use three
QNX Neutrino building blocks: native message passing, kernel pulses,
and a resource manager.

**Time:** ~45 minutes · **Level:** intermediate C
**You need:** QNX SDP 8.0 (free via QNX Everywhere), a QEMU x86_64
target or any supported board, and this repository.

---

## Step 1 — Get the tools

1. Create a free QNX Everywhere account and install the **QNX Software
   Development Platform 8.0**.
2. Source the environment: `. ~/qnx800/qnxsdp-env.sh` (path may vary).
3. Confirm the compiler: `qcc -V` should list `gcc_ntox86_64` and
   `gcc_ntoaarch64le`.

## Step 2 — Register a name and receive messages

On QNX, servers do not open sockets for local IPC — they attach a name
and block in `MsgReceive`:

```c
#include <sys/dispatch.h>
#include <sys/neutrino.h>

name_attach_t *att = name_attach(NULL, "fleetwatch",
                                 NAME_FLAG_ATTACH_GLOBAL);
int rcvid;
union fw_msg msg;
for (;;) {
    rcvid = MsgReceive(att->chid, &msg, sizeof(msg), NULL);
    if (rcvid > 0) {
        /* a client sent us a message: handle it, then unblock it */
        MsgReply(rcvid, EOK, NULL, 0);
    }
}
```

Clients find the server by name and rendezvous:

```c
int coid = name_open("fleetwatch", NAME_FLAG_ATTACH_GLOBAL);
MsgSend(coid, &msg, sizeof(msg), NULL, 0);   /* blocks until reply */
```

Because `MsgSend` is synchronous and priority-inheriting, the daemon
runs at the client's priority while servicing its message — real-time
behaviour you get from the microkernel for free.

> In this repo: `src/fw_ipc_qnx.c` implements exactly this, behind the
> portable API in `include/fw_ipc.h`.

## Step 3 — Add the watchdog pulse

A watchdog that sleeps is a watchdog that drifts. Instead, arm a POSIX
timer that delivers a **pulse** to your own channel:

```c
#include <sys/neutrino.h>
#include <time.h>

struct sigevent ev;
timer_t timerid;
SIGEV_PULSE_INIT(&ev, att->chid, SIGEV_PULSE_PRIO_INHERIT,
                 _PULSE_CODE_MINAVAIL + 3, 0);
timer_create(CLOCK_MONOTONIC, &ev, &timerid);

struct itimerspec it = {0};
it.it_value.tv_nsec = it.it_interval.tv_nsec = 100 * 1000 * 1000; /* 100 ms */
timer_settime(timerid, 0, &it, NULL);
```

Now `MsgReceive` also returns with `rcvid == 0` when the pulse lands;
check `pulse.code` and run one deadline sweep. The daemon never
busy-waits and its worst-case alert latency is one tick plus scheduling
latency.

> In this repo: the sweep is `fw_rules_tick()` in `src/fw_rules.c` —
> pure logic, unit-tested with explicit timestamps in
> `tests/test_rules.c`.

## Step 4 — Publish status as a file: the resource manager

QNX services expose themselves in the filesystem. Attach a path and
answer `read` calls:

```c
#include <sys/resmgr.h>
#include <sys/iofunc.h>

dispatch_t *dpp = dispatch_create();
resmgr_connect_funcs_t cf;  resmgr_io_funcs_t iof;
iofunc_attr_t attr;
iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &cf,
                 _RESMGR_IO_NFUNCS, &iof);
iof.read = my_io_read;
iofunc_attr_init(&attr, S_IFREG | 0444, NULL, NULL);
resmgr_attach(dpp, &rattr, "/dev/fleetwatch", _FTYPE_ANY, 0,
              &cf, &iof, &attr);
/* then loop: dispatch_block(ctp); dispatch_handler(ctp); */
```

From that moment, `cat /dev/fleetwatch` works from any shell — no
custom client required.

> In this repo: `src/fw_resmgr_qnx.c` renders the fleet snapshot as
> text on every read at offset 0.

## Step 5 — Build, boot, break it

```sh
make qnx QNX_ARCH=x86_64
# build a QEMU image with qnx/buildfile (mkifs), boot it, then:
fleetwatchd &
vehicle --id 2 --name camion-02 --period-ms 500 --deadline-ms 1500 \
        --silent-after-sec 4 --silent-for-sec 5 &
cat /dev/fleetwatch
```

Watch the alert fire when the vehicle goes silent, and clear when it
returns. You have built a deterministic watchdog on a microkernel —
the same pattern that guards real fleets, robots and medical devices.

## What you learned

- Native QNX message passing (`name_attach`, `MsgSend`/`MsgReceive`)
  and why its priority inheritance matters for real-time systems.
- Kernel pulses (`SIGEV_PULSE`) as a jitter-free periodic wake-up.
- The resource-manager pattern for giving a service a filesystem face.
- How to keep the decision logic transport-free so it is unit-testable
  on any host (`src/fw_rules.c`, `tests/test_rules.c`).
