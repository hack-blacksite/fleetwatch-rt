/*
 * fwstat - FleetWatch RT status client.
 *
 * Asks fleetwatchd for one snapshot (FW_MSG_QUERY) and prints it. On QNX
 * the same information is also available with `cat /dev/fleetwatch`.
 *
 * Usage: fwstat
 */
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <unistd.h>
#include "fw_ipc.h"

int main(void)
{
    fw_client_t *cli = fw_client_connect(FW_SERVICE_NAME,
                                         (uint32_t)getpid());
    struct fw_reply snap;
    uint32_t i;

    if (cli == NULL) {
        fprintf(stderr, "fwstat: cannot reach fleetwatchd\n");
        return 1;
    }
    if (fw_client_query(cli, &snap) != 0) {
        fprintf(stderr, "fwstat: query failed\n");
        fw_client_disconnect(cli);
        return 1;
    }

    printf("vehicles=%u alerts_total=%llu\n", snap.count,
           (unsigned long long)snap.alerts_total);
    for (i = 0; i < snap.count; i++) {
        const struct fw_vehicle_status *v = &snap.vehicles[i];
        printf("id=%u name=%s period_ms=%u deadline_ms=%u samples=%llu "
               "missed=%llu last_seen_ago_ms=%lld max_jitter_us=%lld "
               "alert=%u\n",
               v->vehicle_id, v->name, v->period_ms, v->deadline_ms,
               (unsigned long long)v->samples,
               (unsigned long long)v->missed,
               (long long)v->last_seen_ago_ms,
               (long long)v->max_jitter_us, v->alert);
    }

    fw_client_disconnect(cli);
    return 0;
}
