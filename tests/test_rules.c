/*
 * test_rules.c - unit tests for the FleetWatch RT rules engine.
 * Pure logic, explicit timestamps: deterministic, no sleeps, no IPC.
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "fw_rules.h"

#define MS(x) ((int64_t)(x) * 1000000LL)

static struct fw_register mk_reg(uint32_t id, const char *name,
                                 uint32_t period, uint32_t deadline)
{
    struct fw_register r;
    memset(&r, 0, sizeof(r));
    r.type = FW_MSG_REGISTER;
    r.vehicle_id = id;
    r.period_ms = period;
    r.deadline_ms = deadline;
    strncpy(r.name, name, FW_NAME_LEN - 1);
    return r;
}

static struct fw_sample mk_sample(uint32_t id, uint64_t seq)
{
    struct fw_sample s;
    memset(&s, 0, sizeof(s));
    s.type = FW_MSG_SAMPLE;
    s.vehicle_id = id;
    s.seq = seq;
    return s;
}

static void test_register_and_sample(void)
{
    struct fw_rules r;
    struct fw_register reg = mk_reg(1, "truck-1", 500, 1500);
    struct fw_sample s = mk_sample(1, 1);

    fw_rules_init(&r);
    assert(fw_rules_register(&r, &reg) == FW_EV_REGISTERED);
    assert(fw_rules_sample(&r, &s, MS(1000)) == FW_EV_NONE);
    assert(fw_rules_find(&r, 1)->samples == 1);
    assert(fw_rules_find(&r, 1)->alert == 0);
    printf("ok: register_and_sample\n");
}

static void test_invalid_registration_rejected(void)
{
    struct fw_rules r;
    struct fw_register bad = mk_reg(0, "bad", 500, 1500);
    struct fw_register bad2 = mk_reg(2, "bad2", 0, 1500);

    fw_rules_init(&r);
    assert(fw_rules_register(&r, &bad) == FW_EV_NONE);
    assert(fw_rules_register(&r, &bad2) == FW_EV_NONE);
    assert(fw_rules_find(&r, 0) == NULL);
    assert(fw_rules_find(&r, 2) == NULL);
    printf("ok: invalid_registration_rejected\n");
}

static void test_no_alert_before_first_sample(void)
{
    struct fw_rules r;
    struct fw_register reg = mk_reg(1, "truck-1", 500, 1500);
    uint32_t raised[4];

    fw_rules_init(&r);
    fw_rules_register(&r, &reg);
    /* Registered but never reported: the tick must not alert. */
    assert(fw_rules_tick(&r, MS(60000), raised, 4) == 0);
    printf("ok: no_alert_before_first_sample\n");
}

static void test_alert_raised_after_deadline(void)
{
    struct fw_rules r;
    struct fw_register reg = mk_reg(1, "truck-1", 500, 1500);
    struct fw_sample s = mk_sample(1, 1);
    uint32_t raised[4];

    fw_rules_init(&r);
    fw_rules_register(&r, &reg);
    fw_rules_sample(&r, &s, MS(1000));
    /* 1.4 s of silence: inside the 1.5 s deadline, no alert. */
    assert(fw_rules_tick(&r, MS(2400), raised, 4) == 0);
    assert(fw_rules_find(&r, 1)->alert == 0);
    /* 1.6 s of silence: deadline crossed, alert raised exactly once. */
    assert(fw_rules_tick(&r, MS(2600), raised, 4) == 1);
    assert(raised[0] == 1);
    assert(fw_rules_find(&r, 1)->alert == 1);
    assert(r.alerts_total == 1);
    /* Still silent on the next tick: no duplicate alert. */
    assert(fw_rules_tick(&r, MS(2700), raised, 4) == 0);
    assert(r.alerts_total == 1);
    printf("ok: alert_raised_after_deadline\n");
}

static void test_alert_cleared_on_return(void)
{
    struct fw_rules r;
    struct fw_register reg = mk_reg(1, "truck-1", 500, 1500);
    struct fw_sample s1 = mk_sample(1, 1);
    struct fw_sample s2 = mk_sample(1, 2);
    uint32_t raised[4];

    fw_rules_init(&r);
    fw_rules_register(&r, &reg);
    fw_rules_sample(&r, &s1, MS(1000));
    assert(fw_rules_tick(&r, MS(3000), raised, 4) == 1);
    assert(fw_rules_sample(&r, &s2, MS(3100)) == FW_EV_ALERT_CLEARED);
    assert(fw_rules_find(&r, 1)->alert == 0);
    printf("ok: alert_cleared_on_return\n");
}

static void test_missed_windows_counted(void)
{
    struct fw_rules r;
    struct fw_register reg = mk_reg(1, "truck-1", 500, 1000);
    struct fw_sample s = mk_sample(1, 1);
    uint32_t raised[4];

    fw_rules_init(&r);
    fw_rules_register(&r, &reg);
    fw_rules_sample(&r, &s, MS(0));
    /* 3.5 s silent with a 1 s deadline => 3 missed windows. */
    fw_rules_tick(&r, MS(3500), raised, 4);
    assert(fw_rules_find(&r, 1)->missed == 3);
    printf("ok: missed_windows_counted\n");
}

static void test_jitter_tracked(void)
{
    struct fw_rules r;
    struct fw_register reg = mk_reg(1, "truck-1", 500, 5000);
    struct fw_sample s1 = mk_sample(1, 1);
    struct fw_sample s2 = mk_sample(1, 2);
    struct fw_sample s3 = mk_sample(1, 3);

    fw_rules_init(&r);
    fw_rules_register(&r, &reg);
    fw_rules_sample(&r, &s1, MS(1000));
    fw_rules_sample(&r, &s2, MS(1500));  /* on period: jitter 0        */
    fw_rules_sample(&r, &s3, MS(2300));  /* 800 ms gap: jitter 300 ms  */
    assert(fw_rules_find(&r, 1)->max_jitter_us == 300000);
    printf("ok: jitter_tracked\n");
}

static void test_two_vehicles_independent(void)
{
    struct fw_rules r;
    struct fw_register a = mk_reg(1, "a", 500, 1000);
    struct fw_register b = mk_reg(2, "b", 500, 10000);
    struct fw_sample sa = mk_sample(1, 1);
    struct fw_sample sb = mk_sample(2, 1);
    uint32_t raised[4];

    fw_rules_init(&r);
    fw_rules_register(&r, &a);
    fw_rules_register(&r, &b);
    fw_rules_sample(&r, &sa, MS(0));
    fw_rules_sample(&r, &sb, MS(0));
    /* At 2 s: only vehicle 1 (1 s deadline) alerts. */
    assert(fw_rules_tick(&r, MS(2000), raised, 4) == 1);
    assert(raised[0] == 1);
    assert(fw_rules_find(&r, 2)->alert == 0);
    printf("ok: two_vehicles_independent\n");
}

static void test_snapshot_contents(void)
{
    struct fw_rules r;
    struct fw_register reg = mk_reg(7, "truck-7", 250, 1000);
    struct fw_sample s = mk_sample(7, 42);
    struct fw_reply snap;

    fw_rules_init(&r);
    fw_rules_register(&r, &reg);
    fw_rules_sample(&r, &s, MS(5000));
    fw_rules_snapshot(&r, MS(5500), &snap);
    assert(snap.type == FW_MSG_REPLY);
    assert(snap.count == 1);
    assert(snap.vehicles[0].vehicle_id == 7);
    assert(snap.vehicles[0].samples == 1);
    assert(snap.vehicles[0].last_seen_ago_ms == 500);
    printf("ok: snapshot_contents\n");
}

/* NOCHE-2026-12-11 */
static void test_health_pct(void)
{
    struct fw_rules r; struct fw_register reg = mk_reg(9, "truck-9", 500, 1500);
    struct fw_sample s = mk_sample(9, 1); uint32_t raised[4];
    fw_rules_init(&r); fw_rules_register(&r, &reg);
    assert(fw_vehicle_health_pct(fw_rules_find(&r, 9), MS(1000)) == 0); /* no sample */
    fw_rules_sample(&r, &s, MS(1000));
    assert(fw_vehicle_health_pct(fw_rules_find(&r, 9), MS(1000)) == 100);
    assert(fw_vehicle_health_pct(fw_rules_find(&r, 9), MS(1750)) == 70); /* half deadline */
    fw_rules_tick(&r, MS(3000), raised, 4);
    assert(fw_vehicle_health_pct(fw_rules_find(&r, 9), MS(3000)) == 0); /* alert */
    assert(fw_vehicle_health_pct(NULL, MS(0)) == 0);
    printf("ok: health_pct\n");
}

int main(void)
{
    test_register_and_sample();
    test_invalid_registration_rejected();
    test_no_alert_before_first_sample();
    test_alert_raised_after_deadline();
    test_alert_cleared_on_return();
    test_missed_windows_counted();
    test_jitter_tracked();
    test_two_vehicles_independent();
    test_snapshot_contents();
    test_health_pct();
    printf("test_rules: ALL 10 TESTS PASSED\n");
    return 0;
}
