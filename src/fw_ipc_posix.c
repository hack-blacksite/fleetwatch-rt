/*
 * fw_ipc_posix.c - POSIX message-queue backend (host development build).
 *
 * Implements the fw_ipc.h contract with POSIX message queues so the full
 * system - daemon, vehicles, watchdog, alerts - can be built and tested
 * on Linux. The QNX target uses fw_ipc_qnx.c instead; application code
 * (fleetwatchd.c, vehicle.c) is identical for both.
 *
 * Layout: one request queue "/<name>_req". Query replies travel on a
 * per-client queue "/<name>_rep_<reply_id>".
 */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <mqueue.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "fw_ipc.h"

struct fw_server {
    mqd_t mq;
    char  qname[64];
    long  tick_ns;
};

struct fw_client {
    mqd_t mq;        /* request queue (write)  */
    mqd_t rep_mq;    /* reply queue (read)     */
    char  rep_qname[64];
    uint32_t reply_id;
};

int64_t fw_now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

static void make_qname(char *buf, size_t cap, const char *name,
                       const char *suffix, uint32_t id, int with_id)
{
    if (with_id)
        snprintf(buf, cap, "/%s_%s_%u", name, suffix, id);
    else
        snprintf(buf, cap, "/%s_%s", name, suffix);
}

fw_server_t *fw_server_create(const char *name, uint32_t tick_ms)
{
    fw_server_t *srv = calloc(1, sizeof(*srv));
    struct mq_attr attr;

    if (srv == NULL)
        return NULL;

    memset(&attr, 0, sizeof(attr));
    /* Depth 10: the portable unprivileged ceiling for mq_maxmsg
     * (/proc/sys/fs/mqueue/msg_max defaults to 10 on Linux). The daemon
     * drains the queue continuously, so depth is never the bottleneck. */
    attr.mq_maxmsg = 10;
    attr.mq_msgsize = (long)FW_MSG_MAX_SIZE;

    make_qname(srv->qname, sizeof(srv->qname), name, "req", 0, 0);
    mq_unlink(srv->qname); /* drop a stale queue from a previous run */
    srv->mq = mq_open(srv->qname, O_CREAT | O_EXCL | O_RDONLY, 0600, &attr);
    if (srv->mq == (mqd_t)-1) {
        free(srv);
        return NULL;
    }
    srv->tick_ns = (long)tick_ms * 1000000L;
    return srv;
}

int fw_server_recv(fw_server_t *srv, union fw_msg *msg, uint64_t *reply_ctx)
{
    struct timespec deadline;
    ssize_t n;

    clock_gettime(CLOCK_REALTIME, &deadline);
    deadline.tv_nsec += srv->tick_ns;
    while (deadline.tv_nsec >= 1000000000L) {
        deadline.tv_nsec -= 1000000000L;
        deadline.tv_sec++;
    }

    n = mq_timedreceive(srv->mq, (char *)msg, FW_MSG_MAX_SIZE, NULL,
                        &deadline);
    if (n < 0) {
        if (errno == ETIMEDOUT) {
            msg->type = FW_MSG_PULSE_TICK;
            *reply_ctx = 0;
            return 0;
        }
        return -1;
    }

    if (msg->type == FW_MSG_QUERY)
        *reply_ctx = msg->query.reply_id;
    else
        *reply_ctx = 0;
    return (int)n;
}

int fw_server_reply(fw_server_t *srv, uint64_t reply_ctx,
                    const void *data, size_t len)
{
    char qname[64];
    mqd_t mq;

    (void)srv;
    if (reply_ctx == 0 || data == NULL || len == 0)
        return 0; /* acknowledgement: nothing to send on this backend */

    make_qname(qname, sizeof(qname), FW_SERVICE_NAME, "rep",
               (uint32_t)reply_ctx, 1);
    mq = mq_open(qname, O_WRONLY);
    if (mq == (mqd_t)-1)
        return -1;
    if (mq_send(mq, (const char *)data, len, 0) != 0) {
        mq_close(mq);
        return -1;
    }
    mq_close(mq);
    return 0;
}

void fw_server_destroy(fw_server_t *srv)
{
    if (srv == NULL)
        return;
    mq_close(srv->mq);
    mq_unlink(srv->qname);
    free(srv);
}

fw_client_t *fw_client_connect(const char *name, uint32_t reply_id)
{
    fw_client_t *cli = calloc(1, sizeof(*cli));
    char qname[64];
    struct mq_attr attr;

    if (cli == NULL)
        return NULL;
    cli->reply_id = reply_id;

    make_qname(qname, sizeof(qname), name, "req", 0, 0);
    cli->mq = mq_open(qname, O_WRONLY);
    if (cli->mq == (mqd_t)-1) {
        free(cli);
        return NULL;
    }

    memset(&attr, 0, sizeof(attr));
    attr.mq_maxmsg = 4;
    attr.mq_msgsize = (long)FW_MSG_MAX_SIZE;
    make_qname(cli->rep_qname, sizeof(cli->rep_qname), name, "rep",
               reply_id, 1);
    mq_unlink(cli->rep_qname);
    cli->rep_mq = mq_open(cli->rep_qname, O_CREAT | O_EXCL | O_RDONLY,
                          0600, &attr);
    if (cli->rep_mq == (mqd_t)-1) {
        mq_close(cli->mq);
        free(cli);
        return NULL;
    }
    return cli;
}

int fw_client_send(fw_client_t *cli, const void *msg, size_t len)
{
    return mq_send(cli->mq, (const char *)msg, len, 1) == 0 ? 0 : -1;
}

int fw_client_query(fw_client_t *cli, struct fw_reply *out)
{
    struct fw_query q;
    ssize_t n;

    memset(&q, 0, sizeof(q));
    q.type = FW_MSG_QUERY;
    q.reply_id = cli->reply_id;
    if (mq_send(cli->mq, (const char *)&q, sizeof(q), 1) != 0)
        return -1;
    n = mq_receive(cli->rep_mq, (char *)out, FW_MSG_MAX_SIZE, NULL);
    if (n < 0 || out->type != FW_MSG_REPLY)
        return -1;
    return 0;
}

void fw_client_disconnect(fw_client_t *cli)
{
    if (cli == NULL)
        return;
    mq_close(cli->mq);
    mq_close(cli->rep_mq);
    mq_unlink(cli->rep_qname);
    free(cli);
}
