/*
 * fw_rules.c - FleetWatch RT watchdog rules engine (implementation).
 */
#include <string.h>
#include "fw_rules.h"

#define NS_PER_MS 1000000LL
#define NS_PER_US 1000LL

void fw_rules_init(struct fw_rules *r)
{
    memset(r, 0, sizeof(*r));
}

static struct fw_vehicle_state *find_mut(struct fw_rules *r, uint32_t id)
{
    int i;
    for (i = 0; i < FW_MAX_VEHICLES; i++) {
        if (r->vehicles[i].used && r->vehicles[i].vehicle_id == id)
            return &r->vehicles[i];
    }
    return NULL;
}

const struct fw_vehicle_state *fw_rules_find(const struct fw_rules *r,
                                             uint32_t vehicle_id)
{
    int i;
    for (i = 0; i < FW_MAX_VEHICLES; i++) {
        if (r->vehicles[i].used && r->vehicles[i].vehicle_id == vehicle_id)
            return &r->vehicles[i];
    }
    return NULL;
}

enum fw_event fw_rules_register(struct fw_rules *r,
                                const struct fw_register *reg)
{
    struct fw_vehicle_state *v;
    int i;

    if (reg->vehicle_id == 0 || reg->period_ms == 0 || reg->deadline_ms == 0)
        return FW_EV_NONE;

    v = find_mut(r, reg->vehicle_id);
    if (v == NULL) {
        for (i = 0; i < FW_MAX_VEHICLES; i++) {
            if (!r->vehicles[i].used) {
                v = &r->vehicles[i];
                break;
            }
        }
        if (v == NULL)
            return FW_EV_NONE; /* table full */
        memset(v, 0, sizeof(*v));
        v->used = 1;
        v->vehicle_id = reg->vehicle_id;
    }

    v->period_ms = reg->period_ms;
    v->deadline_ms = reg->deadline_ms;
    strncpy(v->name, reg->name, FW_NAME_LEN - 1);
    v->name[FW_NAME_LEN - 1] = '\0';
    /* A (re)registration restarts the watchdog window: the vehicle gets one
     * full deadline from its first sample; until then the tick uses the
     * registration time base set by the first sample. last_seen_ns stays 0
     * meaning "no sample yet" and the tick skips such vehicles. */
    return FW_EV_REGISTERED;
}

enum fw_event fw_rules_sample(struct fw_rules *r,
                              const struct fw_sample *s,
                              int64_t now_ns)
{
    struct fw_vehicle_state *v = find_mut(r, s->vehicle_id);
    enum fw_event ev = FW_EV_NONE;

    if (v == NULL)
        return FW_EV_NONE;

    if (v->samples > 0 && v->period_ms > 0 && !v->alert) {
        /* Jitter: |actual inter-arrival - promised period|. Skipped for
         * the first sample after an outage: that gap was downtime, not
         * link jitter, and counting it would poison the statistic. */
        int64_t expected = (int64_t)v->period_ms * NS_PER_MS;
        int64_t actual = now_ns - v->last_arrival_ns;
        int64_t jitter = actual - expected;
        if (jitter < 0)
            jitter = -jitter;
        jitter /= NS_PER_US;
        if (jitter > v->max_jitter_us)
            v->max_jitter_us = jitter;
    }

    v->samples++;
    v->has_sample = 1;
    v->last_seq = s->seq;
    v->last_seen_ns = now_ns;
    v->last_arrival_ns = now_ns;

    if (v->alert) {
        v->alert = 0;
        ev = FW_EV_ALERT_CLEARED;
    }
    return ev;
}

int fw_rules_tick(struct fw_rules *r, int64_t now_ns,
                  uint32_t *raised_ids, int max_ids)
{
    int raised = 0;
    int i;

    for (i = 0; i < FW_MAX_VEHICLES; i++) {
        struct fw_vehicle_state *v = &r->vehicles[i];
        int64_t silent_ns;

        if (!v->used || !v->has_sample)
            continue; /* never reported yet: nothing to watch */

        silent_ns = now_ns - v->last_seen_ns;
        if (silent_ns > (int64_t)v->deadline_ms * NS_PER_MS) {
            /* Count one miss per full deadline window elapsed. */
            int64_t windows = silent_ns / ((int64_t)v->deadline_ms * NS_PER_MS);
            v->missed = (uint64_t)windows;
            if (!v->alert) {
                v->alert = 1;
                r->alerts_total++;
                if (raised_ids != NULL && raised < max_ids)
                    raised_ids[raised] = v->vehicle_id;
                raised++;
            }
        }
    }
    return raised;
}

void fw_rules_snapshot(const struct fw_rules *r, int64_t now_ns,
                       struct fw_reply *out)
{
    int i, n = 0;

    memset(out, 0, sizeof(*out));
    out->type = FW_MSG_REPLY;
    out->alerts_total = r->alerts_total;

    for (i = 0; i < FW_MAX_VEHICLES; i++) {
        const struct fw_vehicle_state *v = &r->vehicles[i];
        struct fw_vehicle_status *row;

        if (!v->used)
            continue;
        row = &out->vehicles[n++];
        row->vehicle_id = v->vehicle_id;
        row->period_ms = v->period_ms;
        row->deadline_ms = v->deadline_ms;
        row->samples = v->samples;
        row->missed = v->missed;
        row->last_seen_ago_ms = (!v->has_sample)
            ? -1
            : (now_ns - v->last_seen_ns) / NS_PER_MS;
        row->max_jitter_us = v->max_jitter_us;
        row->alert = (uint32_t)v->alert;
        strncpy(row->name, v->name, FW_NAME_LEN - 1);
        row->name[FW_NAME_LEN - 1] = '\0';
    }
    out->count = (uint32_t)n;
}

/* NOCHE-2026-12-11 */
int fw_vehicle_health_pct(const struct fw_vehicle_state *v, int64_t now_ns)
{
    int64_t silent_ms, jitter_pct, score;
    if (v == NULL || !v->used || !v->has_sample || v->alert)
        return 0;
    silent_ms = (now_ns - v->last_seen_ns) / NS_PER_MS;
    if (silent_ms < 0) silent_ms = 0;
    score = 100 - (v->deadline_ms ? (silent_ms * 60) / (int64_t)v->deadline_ms : 60);
    jitter_pct = v->period_ms ? (v->max_jitter_us / 1000) * 100 / (int64_t)v->period_ms : 100;
    if (jitter_pct > 40) jitter_pct = 40;
    score -= jitter_pct;
    if (score < 0) score = 0;
    if (score > 100) score = 100;
    return (int)score;
}
