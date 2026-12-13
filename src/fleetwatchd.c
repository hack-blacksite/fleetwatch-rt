/*
 * fleetwatchd - FleetWatch RT watchdog daemon.
 *
 * One receive loop, no polling: the daemon blocks in fw_server_recv()
 * and wakes for exactly three reasons - a vehicle registered, a vehicle
 * sent a telemetry sample, or the watchdog tick fired. On every tick the
 * rules engine checks each vehicle against its promised deadline; a
 * silent vehicle raises an alert the moment its deadline passes.
 *
 * On QNX 8.0 the same binary additionally publishes /dev/fleetwatch
 * through the resource manager in fw_resmgr_qnx.c.
 *
 * Usage: fleetwatchd [--tick-ms N] [--status-every-sec N]
 */
#define _POSIX_C_SOURCE 200809L

#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fw_ipc.h"
#include "fw_rules.h"

#if defined(__QNX__) || defined(__QNXNTO__)
#include "fw_resmgr.h"
#endif

static volatile sig_atomic_t g_stop = 0;

static void on_signal(int sig)
{
    (void)sig;
    g_stop = 1;
}

static void print_status(struct fw_rules *rules)
{
    struct fw_reply snap;
    uint32_t i;

    fw_rules_snapshot(rules, fw_now_ns(), &snap);
    printf("[fleetwatchd] vehicles=%u alerts_total=%llu\n",
           snap.count, (unsigned long long)snap.alerts_total);
    for (i = 0; i < snap.count; i++) {
        const struct fw_vehicle_status *v = &snap.vehicles[i];
        printf("  id=%u %-16s samples=%llu missed=%llu "
               "last_seen_ago_ms=%lld max_jitter_us=%lld %s\n",
               v->vehicle_id, v->name,
               (unsigned long long)v->samples,
               (unsigned long long)v->missed,
               (long long)v->last_seen_ago_ms,
               (long long)v->max_jitter_us,
               v->alert ? "ALERT" : "ok");
    }
    fflush(stdout);
}

int main(int argc, char **argv)
{
    uint32_t tick_ms = 100;
    int status_every_sec = 5;
    int i;
    fw_server_t *srv;
    struct fw_rules rules;
    pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    int64_t last_status_ns = 0;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--tick-ms") == 0 && i + 1 < argc)
            tick_ms = (uint32_t)atoi(argv[++i]);
        else if (strcmp(argv[i], "--status-every-sec") == 0 && i + 1 < argc)
            status_every_sec = atoi(argv[++i]);
    }

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);

    fw_rules_init(&rules);

    srv = fw_server_create(FW_SERVICE_NAME, tick_ms);
    if (srv == NULL) {
        fprintf(stderr, "fleetwatchd: cannot create service endpoint\n");
        return 1;
    }

#if defined(__QNX__) || defined(__QNXNTO__)
    if (fw_resmgr_start(&rules, &lock) == 0)
        printf("[fleetwatchd] resource manager at /dev/fleetwatch\n");
    else
        fprintf(stderr, "fleetwatchd: resource manager failed to start\n");
#endif

    printf("[fleetwatchd] FleetWatch RT up (tick=%u ms)\n", tick_ms);
    fflush(stdout);

    while (!g_stop) {
        union fw_msg msg;
        uint64_t reply_ctx = 0;
        int n = fw_server_recv(srv, &msg, &reply_ctx);

        if (n < 0)
            break;

        pthread_mutex_lock(&lock);
        if (n == 0 && msg.type == FW_MSG_PULSE_TICK) {
            uint32_t raised[FW_MAX_VEHICLES];
            int r = fw_rules_tick(&rules, fw_now_ns(), raised,
                                  FW_MAX_VEHICLES);
            int k;
            for (k = 0; k < r; k++) {
                const struct fw_vehicle_state *v =
                    fw_rules_find(&rules, raised[k]);
                printf("[fleetwatchd] ALERT vehicle %u (%s) missed its "
                       "deadline (%u ms)\n",
                       raised[k], v ? v->name : "?", v ? v->deadline_ms : 0);
            }
            if (r > 0)
                fflush(stdout);
        } else if (msg.type == FW_MSG_REGISTER) {
            if (fw_rules_register(&rules, &msg.reg) == FW_EV_REGISTERED) {
                printf("[fleetwatchd] registered vehicle %u (%s) "
                       "period=%u ms deadline=%u ms\n",
                       msg.reg.vehicle_id, msg.reg.name,
                       msg.reg.period_ms, msg.reg.deadline_ms);
                fflush(stdout);
            }
            fw_server_reply(srv, reply_ctx, NULL, 0);
        } else if (msg.type == FW_MSG_SAMPLE) {
            if (fw_rules_sample(&rules, &msg.sample, fw_now_ns())
                    == FW_EV_ALERT_CLEARED) {
                printf("[fleetwatchd] vehicle %u (%s) back online, "
                       "alert cleared\n",
                       msg.sample.vehicle_id,
                       fw_rules_find(&rules, msg.sample.vehicle_id)
                           ? fw_rules_find(&rules, msg.sample.vehicle_id)->name
                           : "?");
                fflush(stdout);
            }
            fw_server_reply(srv, reply_ctx, NULL, 0);
        } else if (msg.type == FW_MSG_QUERY) {
            struct fw_reply snap;
            fw_rules_snapshot(&rules, fw_now_ns(), &snap);
            fw_server_reply(srv, reply_ctx, &snap, sizeof(snap));
        }
        pthread_mutex_unlock(&lock);

        if (status_every_sec > 0) {
            int64_t now = fw_now_ns();
            if (now - last_status_ns >= (int64_t)status_every_sec * 1000000000LL) {
                last_status_ns = now;
                pthread_mutex_lock(&lock);
                print_status(&rules);
                pthread_mutex_unlock(&lock);
            }
        }
    }

    printf("[fleetwatchd] shutting down\n");
    fw_server_destroy(srv);
    return 0;
}
