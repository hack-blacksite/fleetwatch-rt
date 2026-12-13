/*
 * fw_resmgr.h - QNX resource-manager front end for FleetWatch RT.
 *
 * On QNX the daemon publishes its live fleet status as a file,
 * /dev/fleetwatch, using the resource-manager framework - the standard
 * QNX way to give a service a filesystem face. Operators and scripts can
 * simply `cat /dev/fleetwatch` to see every vehicle, its sample count,
 * its deadline state and its worst jitter. No custom client needed.
 *
 * QNX only: the host build does not provide this entry point.
 */
#ifndef FW_RESMGR_H
#define FW_RESMGR_H

#include <pthread.h>
#include "fw_rules.h"

/* Start the resource-manager dispatch thread. Returns 0 on success.
 * `rules` is shared with the daemon's receive loop; every access is
 * serialized with `lock`. */
int fw_resmgr_start(struct fw_rules *rules, pthread_mutex_t *lock);

#endif /* FW_RESMGR_H */
