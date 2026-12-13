/*
 * fw_ipc.h - FleetWatch RT transport abstraction.
 *
 * One API, two backends:
 *
 *  - QNX native (fw_ipc_qnx.c, compiled by qcc for QNX 8.0): name_attach /
 *    name_open + MsgSend / MsgReceive / MsgReply, with the watchdog tick
 *    delivered as a kernel pulse from a POSIX timer (SIGEV_PULSE). This is
 *    the microkernel message passing QNX is built around: synchronous,
 *    priority-inheriting, no shared memory required.
 *
 *  - POSIX host (fw_ipc_posix.c): POSIX message queues with a timed
 *    receive that synthesizes the same tick. Used to develop and run the
 *    automated test battery on Linux before the QNX target is available.
 *
 * The daemon and the vehicle clients only see this header.
 */
#ifndef FW_IPC_H
#define FW_IPC_H

#include <stddef.h>
#include <stdint.h>
#include "fw_proto.h"

/* Well-known service name (QNX name_attach path / POSIX queue base). */
#define FW_SERVICE_NAME "fleetwatch"

/* Opaque handles. */
typedef struct fw_server fw_server_t;
typedef struct fw_client fw_client_t;

/* --- server side ------------------------------------------------------ */

/* Create the service endpoint. tick_ms is the watchdog tick period.
 * Returns NULL on failure. */
fw_server_t *fw_server_create(const char *name, uint32_t tick_ms);

/* Block until a message arrives or the watchdog tick fires.
 * On a client message: returns the message length (>0), msg filled, and
 * *reply_ctx set to an opaque token for fw_server_reply().
 * On a tick: returns 0 and msg->type == FW_MSG_PULSE_TICK.
 * On error: returns -1. */
int fw_server_recv(fw_server_t *srv, union fw_msg *msg, uint64_t *reply_ctx);

/* Reply to the client identified by reply_ctx (the snapshot for a query,
 * or a zero-length acknowledgement when len == 0). Returns 0 on success. */
int fw_server_reply(fw_server_t *srv, uint64_t reply_ctx,
                    const void *data, size_t len);

void fw_server_destroy(fw_server_t *srv);

/* --- client side ------------------------------------------------------ */

/* Connect to the service. reply_id must be unique per client process on
 * the POSIX backend (use the pid); ignored on QNX. */
fw_client_t *fw_client_connect(const char *name, uint32_t reply_id);

/* Send a fire-and-forget message (REGISTER / SAMPLE). On QNX this still
 * performs a MsgSend and waits for the daemon's immediate ack, which is
 * the native rendezvous semantic. Returns 0 on success. */
int fw_client_send(fw_client_t *cli, const void *msg, size_t len);

/* Send a QUERY and wait for the snapshot reply. Returns 0 on success. */
int fw_client_query(fw_client_t *cli, struct fw_reply *out);

void fw_client_disconnect(fw_client_t *cli);

/* Monotonic clock in nanoseconds (CLOCK_MONOTONIC on both platforms). */
int64_t fw_now_ns(void);

#endif /* FW_IPC_H */
