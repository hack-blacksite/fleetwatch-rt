/*
 * fw_ipc_qnx.c - QNX 8.0 native message-passing backend.
 *
 * This is the target transport for FleetWatch RT on QNX Neutrino:
 *
 *  - The daemon registers a global name with name_attach() and blocks in
 *    MsgReceive(). Clients find it with name_open() and rendezvous with
 *    MsgSend(). Message passing is synchronous and priority-inheriting:
 *    a high-priority vehicle client preempts lower-priority work while
 *    its message is being serviced, which is exactly the behaviour a
 *    real-time fleet watchdog wants.
 *
 *  - The watchdog tick is a kernel pulse: a POSIX timer armed with
 *    SIGEV_PULSE delivers a pulse to the daemon's own channel every
 *    tick_ms, so the receive loop never polls and never busy-waits.
 *
 * Compiled only by qcc for QNX targets (the whole file is guarded by
 * __QNXNTO__); the host build uses fw_ipc_posix.c with the same API.
 *
 * FleetWatch RT - HACK-BLACKSITE / GlobalTrackExpress
 */
#if defined(__QNX__) || defined(__QNXNTO__)

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <sys/dispatch.h>
#include <sys/neutrino.h>
#include <sys/netmgr.h>

#include "fw_ipc.h"

#define FW_PULSE_TICK_CODE (_PULSE_CODE_MINAVAIL + 3)

struct fw_server {
    name_attach_t *attach;
    timer_t        timerid;
    int            chid;
};

struct fw_client {
    int coid;
};

int64_t fw_now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

fw_server_t *fw_server_create(const char *name, uint32_t tick_ms)
{
    fw_server_t *srv = calloc(1, sizeof(*srv));
    struct sigevent ev;
    struct itimerspec itime;
    long tick_ns;

    if (srv == NULL)
        return NULL;

    srv->attach = name_attach(NULL, name, NAME_FLAG_ATTACH_GLOBAL);
    if (srv->attach == NULL) {
        free(srv);
        return NULL;
    }
    srv->chid = srv->attach->chid;

    /* Arm the watchdog pulse timer on our own channel. */
    tick_ns = (long)tick_ms * 1000000L;
    SIGEV_PULSE_INIT(&ev, srv->chid, SIGEV_PULSE_PRIO_INHERIT,
                     FW_PULSE_TICK_CODE, 0);
    if (timer_create(CLOCK_MONOTONIC, &ev, &srv->timerid) != 0) {
        name_detach(srv->attach, 0);
        free(srv);
        return NULL;
    }
    memset(&itime, 0, sizeof(itime));
    itime.it_value.tv_sec = tick_ns / 1000000000L;
    itime.it_value.tv_nsec = tick_ns % 1000000000L;
    itime.it_interval = itime.it_value;
    if (timer_settime(srv->timerid, 0, &itime, NULL) != 0) {
        timer_delete(srv->timerid);
        name_detach(srv->attach, 0);
        free(srv);
        return NULL;
    }
    return srv;
}

int fw_server_recv(fw_server_t *srv, union fw_msg *msg, uint64_t *reply_ctx)
{
    union {
        union fw_msg  fw;
        struct _pulse pulse;
    } buf;
    int rcvid;

    for (;;) {
        rcvid = MsgReceive(srv->chid, &buf, sizeof(buf), NULL);
        if (rcvid == -1) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        if (rcvid == 0) {
            /* A pulse: ours is the watchdog tick. */
            if (buf.pulse.code == FW_PULSE_TICK_CODE) {
                msg->type = FW_MSG_PULSE_TICK;
                *reply_ctx = 0;
                return 0;
            }
            continue; /* unrelated pulse (e.g. disconnect): ignore */
        }
        break;
    }

    memcpy(msg, &buf.fw, sizeof(*msg));
    *reply_ctx = (uint64_t)rcvid;
    return (int)sizeof(*msg);
}

int fw_server_reply(fw_server_t *srv, uint64_t reply_ctx,
                    const void *data, size_t len)
{
    (void)srv;
    if (reply_ctx == 0)
        return 0;
    /* Unblock the client: snapshot bytes for a query, empty ack otherwise. */
    return MsgReply((int)reply_ctx, EOK, data, (int)len) == -1 ? -1 : 0;
}

void fw_server_destroy(fw_server_t *srv)
{
    if (srv == NULL)
        return;
    timer_delete(srv->timerid);
    name_detach(srv->attach, 0);
    free(srv);
}

fw_client_t *fw_client_connect(const char *name, uint32_t reply_id)
{
    fw_client_t *cli = calloc(1, sizeof(*cli));

    (void)reply_id; /* QNX replies travel on the MsgSend rendezvous */
    if (cli == NULL)
        return NULL;
    cli->coid = name_open(name, NAME_FLAG_ATTACH_GLOBAL);
    if (cli->coid == -1) {
        free(cli);
        return NULL;
    }
    return cli;
}

int fw_client_send(fw_client_t *cli, const void *msg, size_t len)
{
    /* MsgSend blocks until the daemon replies with its ack: the native
     * rendezvous. No reply payload is needed for REGISTER / SAMPLE. */
    return MsgSend(cli->coid, msg, (int)len, NULL, 0) == -1 ? -1 : 0;
}

int fw_client_query(fw_client_t *cli, struct fw_reply *out)
{
    struct fw_query q;
    int n;

    memset(&q, 0, sizeof(q));
    q.type = FW_MSG_QUERY;
    n = MsgSend(cli->coid, &q, sizeof(q), out, sizeof(*out));
    if (n == -1 || out->type != FW_MSG_REPLY)
        return -1;
    return 0;
}

void fw_client_disconnect(fw_client_t *cli)
{
    if (cli == NULL)
        return;
    name_close(cli->coid);
    free(cli);
}

#endif /* __QNX__ / __QNXNTO__ */
