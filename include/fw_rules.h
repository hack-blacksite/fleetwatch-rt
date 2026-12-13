/*
 * fw_rules.h - FleetWatch RT watchdog rules engine.
 *
 * Pure decision logic: no I/O, no IPC, no clock syscalls. The daemon feeds
 * it events with explicit timestamps, which makes the engine fully unit
 * testable on any host and deterministic under test.
 *
 * The rule that matters for a fleet operator: every vehicle promises a
 * reporting period and a hard deadline. If the deadline passes with no
 * sample, the vehicle enters ALERT (possible breakdown, theft, coverage
 * loss) and the operator is notified. Arrival jitter against the promised
 * period is tracked so degraded links are visible before they go silent.
 */
#ifndef FW_RULES_H
#define FW_RULES_H

#include <stdint.h>
#include "fw_proto.h"

struct fw_vehicle_state {
    int      used;
    uint32_t vehicle_id;
    uint32_t period_ms;
    uint32_t deadline_ms;
    char     name[FW_NAME_LEN];

    uint64_t samples;
    uint64_t missed;
    uint64_t last_seq;
    int      has_sample;       /* 0 until the first sample arrives         */
    int64_t  last_seen_ns;     /* daemon monotonic time of last sample     */
    int64_t  last_arrival_ns;  /* previous arrival, for jitter             */
    int64_t  max_jitter_us;
    int      alert;            /* currently in alert state                 */
};

struct fw_rules {
    struct fw_vehicle_state vehicles[FW_MAX_VEHICLES];
    uint64_t alerts_total;     /* alerts raised since start                */
};

/* Events the engine returns so the caller can log/notify. */
enum fw_event {
    FW_EV_NONE = 0,
    FW_EV_REGISTERED,
    FW_EV_ALERT_RAISED,        /* vehicle crossed its deadline             */
    FW_EV_ALERT_CLEARED        /* vehicle reported again after an alert    */
};

void fw_rules_init(struct fw_rules *r);

/* Register (or re-register) a vehicle. Returns FW_EV_REGISTERED or
 * FW_EV_NONE if the table is full / id invalid. */
enum fw_event fw_rules_register(struct fw_rules *r,
                                const struct fw_register *reg);

/* Feed one sample. now_ns is the daemon's monotonic receive time.
 * Returns FW_EV_ALERT_CLEARED if this sample ends an alert, else NONE. */
enum fw_event fw_rules_sample(struct fw_rules *r,
                              const struct fw_sample *s,
                              int64_t now_ns);

/* Watchdog tick: check every vehicle against its deadline at now_ns.
 * Fills raised_ids (capacity max_ids) with the ids that entered alert on
 * this tick and returns how many were written. A vehicle already in alert
 * is not re-reported, but its miss counter keeps growing per deadline
 * window elapsed. */
int fw_rules_tick(struct fw_rules *r, int64_t now_ns,
                  uint32_t *raised_ids, int max_ids);

/* Copy a status snapshot into out (for FW_MSG_REPLY). */
void fw_rules_snapshot(const struct fw_rules *r, int64_t now_ns,
                       struct fw_reply *out);

/* Find a vehicle state by id, or NULL. */
const struct fw_vehicle_state *fw_rules_find(const struct fw_rules *r,
                                             uint32_t vehicle_id);

/* 0-100 link health: 100 fresh+low jitter, 0 in alert/no sample.
 * Deterministic, no I/O: silence vs deadline and jitter vs period. */
int fw_vehicle_health_pct(const struct fw_vehicle_state *v, int64_t now_ns);

#endif /* FW_RULES_H */
