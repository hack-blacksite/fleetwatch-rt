/*
 * vehicle - FleetWatch RT vehicle unit simulator.
 *
 * Stands in for an on-board unit in a delivery truck: it registers with
 * fleetwatchd promising a reporting period and a deadline, then sends a
 * telemetry sample every period with clock_nanosleep() precision. To
 * demonstrate the watchdog it can inject jitter, or go silent for a
 * while ("--silent-for") to simulate a breakdown / coverage loss, then
 * come back.
 *
 * Usage:
 *   vehicle --id N --name NAME [--period-ms 500] [--deadline-ms 1500]
 *           [--jitter-ms 0] [--silent-after-sec S] [--silent-for-sec S]
 *           [--count N]   (0 = run until killed)
 */
#define _POSIX_C_SOURCE 200809L

#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "fw_ipc.h"

static void sleep_until(int64_t target_ns)
{
    struct timespec ts;
    ts.tv_sec = target_ns / 1000000000LL;
    ts.tv_nsec = target_ns % 1000000000LL;
    clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &ts, NULL);
}

int main(int argc, char **argv)
{
    uint32_t id = 1;
    const char *name = "truck";
    uint32_t period_ms = 500;
    uint32_t deadline_ms = 1500;
    uint32_t jitter_ms = 0;
    int silent_after_sec = -1;
    int silent_for_sec = 0;
    long count = 0;
    int i;

    fw_client_t *cli;
    struct fw_register reg;
    int64_t start_ns, next_ns, silent_start_ns = 0;
    int silence_done = 0;
    long sent = 0;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--id") == 0 && i + 1 < argc)
            id = (uint32_t)atoi(argv[++i]);
        else if (strcmp(argv[i], "--name") == 0 && i + 1 < argc)
            name = argv[++i];
        else if (strcmp(argv[i], "--period-ms") == 0 && i + 1 < argc)
            period_ms = (uint32_t)atoi(argv[++i]);
        else if (strcmp(argv[i], "--deadline-ms") == 0 && i + 1 < argc)
            deadline_ms = (uint32_t)atoi(argv[++i]);
        else if (strcmp(argv[i], "--jitter-ms") == 0 && i + 1 < argc)
            jitter_ms = (uint32_t)atoi(argv[++i]);
        else if (strcmp(argv[i], "--silent-after-sec") == 0 && i + 1 < argc)
            silent_after_sec = atoi(argv[++i]);
        else if (strcmp(argv[i], "--silent-for-sec") == 0 && i + 1 < argc)
            silent_for_sec = atoi(argv[++i]);
        else if (strcmp(argv[i], "--count") == 0 && i + 1 < argc)
            count = atol(argv[++i]);
    }

    /* Best effort: ask for FIFO scheduling like a real on-board unit.
     * Not fatal if the platform denies it (unprivileged host runs). */
    {
        struct sched_param sp;
        sp.sched_priority = 10;
        if (sched_setscheduler(0, SCHED_FIFO, &sp) != 0)
            fprintf(stderr, "vehicle %u: FIFO scheduling not granted, "
                            "continuing with default policy\n", id);
    }

    cli = fw_client_connect(FW_SERVICE_NAME, (uint32_t)getpid());
    if (cli == NULL) {
        fprintf(stderr, "vehicle %u: cannot reach fleetwatchd\n", id);
        return 1;
    }

    memset(&reg, 0, sizeof(reg));
    reg.type = FW_MSG_REGISTER;
    reg.vehicle_id = id;
    reg.period_ms = period_ms;
    reg.deadline_ms = deadline_ms;
    strncpy(reg.name, name, FW_NAME_LEN - 1);
    if (fw_client_send(cli, &reg, sizeof(reg)) != 0) {
        fprintf(stderr, "vehicle %u: register failed\n", id);
        return 1;
    }
    printf("[vehicle %u] %s registered (period=%u ms deadline=%u ms)\n",
           id, name, period_ms, deadline_ms);
    fflush(stdout);

    srand((unsigned)(getpid() ^ (unsigned)time(NULL)));
    start_ns = fw_now_ns();
    next_ns = start_ns;

    while (count == 0 || sent < count) {
        int64_t now = fw_now_ns();
        int silent = 0;

        if (silent_after_sec >= 0) {
            if (!silence_done && silent_start_ns == 0 &&
                now - start_ns >= (int64_t)silent_after_sec * 1000000000LL) {
                silent_start_ns = now;
                printf("[vehicle %u] going silent for %d s (simulated "
                       "fault)\n", id, silent_for_sec);
                fflush(stdout);
            }
            if (silent_start_ns != 0) {
                if (now - silent_start_ns
                        < (int64_t)silent_for_sec * 1000000000LL) {
                    silent = 1;
                } else {
                    silent_start_ns = 0;
                    silence_done = 1; /* one fault per run */
                    printf("[vehicle %u] back from silence\n", id);
                    fflush(stdout);
                }
            }
        }

        if (!silent) {
            struct fw_sample s;
            memset(&s, 0, sizeof(s));
            s.type = FW_MSG_SAMPLE;
            s.vehicle_id = id;
            s.seq = (uint64_t)(sent + 1);
            s.send_mono_ns = now;
            s.speed_kmh_x10 = 420 + (rand() % 200);       /* 42.0-62.0 km/h */
            s.temp_c_x10 = 55 + (rand() % 30);
            s.lat_e7 = 89355000 + (int)(sent * 10);       /* Panama City    */
            s.lon_e7 = -795166000 - (int)(sent * 10);
            if (fw_client_send(cli, &s, sizeof(s)) != 0) {
                fprintf(stderr, "vehicle %u: send failed\n", id);
                break;
            }
            sent++;
        }

        next_ns += (int64_t)period_ms * 1000000LL;
        if (jitter_ms > 0) {
            int64_t j = (int64_t)(rand() % (2 * (int)jitter_ms + 1))
                        - (int64_t)jitter_ms;
            next_ns += j * 1000000LL;
        }
        if (next_ns <= fw_now_ns())
            next_ns = fw_now_ns() + (int64_t)period_ms * 1000000LL;
        sleep_until(next_ns);
    }

    printf("[vehicle %u] done, %ld samples sent\n", id, sent);
    fw_client_disconnect(cli);
    return 0;
}
