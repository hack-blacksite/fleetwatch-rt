/*
 * fw_resmgr_qnx.c - /dev/fleetwatch resource manager (QNX 8.0 only).
 *
 * Classic QNX resource manager: dispatch_create / resmgr_attach /
 * dispatch_block loop in its own thread, one io_read handler that renders
 * the rules-engine snapshot as plain text. Compiled only by qcc; guarded
 * by __QNXNTO__ so host builds skip it entirely.
 */
#if defined(__QNX__) || defined(__QNXNTO__)

/* Use the iofunc OCB (carries the read offset); must be defined before
 * any header that pulls in sys/resmgr.h (sys/dispatch.h does), which
 * otherwise defaults RESMGR_OCB_T to void. */
typedef struct _iofunc_ocb iofunc_ocb_t;
#define RESMGR_OCB_T iofunc_ocb_t

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/resmgr.h>

#include "fw_ipc.h"
#include "fw_resmgr.h"

#define FW_RESMGR_PATH "/dev/fleetwatch"
#define FW_TEXT_CAP    8192

static struct fw_rules   *g_rules;
static pthread_mutex_t   *g_lock;
static char               g_text[FW_TEXT_CAP];
static size_t             g_text_len;

static void render_text(void)
{
    struct fw_reply snap;
    uint32_t i;
    int n;

    pthread_mutex_lock(g_lock);
    fw_rules_snapshot(g_rules, fw_now_ns(), &snap);
    pthread_mutex_unlock(g_lock);

    n = snprintf(g_text, sizeof(g_text),
                 "FleetWatch RT - fleet status\n"
                 "alerts_total=%llu\n"
                 "vehicles=%u\n",
                 (unsigned long long)snap.alerts_total, snap.count);
    if (n < 0)
        n = 0;
    for (i = 0; i < snap.count && (size_t)n < sizeof(g_text); i++) {
        const struct fw_vehicle_status *v = &snap.vehicles[i];
        n += snprintf(g_text + n, sizeof(g_text) - (size_t)n,
                      "id=%u name=%s period_ms=%u deadline_ms=%u "
                      "samples=%llu missed=%llu last_seen_ago_ms=%lld "
                      "max_jitter_us=%lld alert=%u\n",
                      v->vehicle_id, v->name, v->period_ms, v->deadline_ms,
                      (unsigned long long)v->samples,
                      (unsigned long long)v->missed,
                      (long long)v->last_seen_ago_ms,
                      (long long)v->max_jitter_us, v->alert);
    }
    g_text_len = (size_t)n;
}

static int fw_io_read(resmgr_context_t *ctp, io_read_t *msg,
                      RESMGR_OCB_T *ocb)
{
    int status;
    size_t avail, n;

    status = iofunc_read_verify(ctp, msg, ocb, NULL);
    if (status != EOK)
        return status;
    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE)
        return ENOSYS;

    if (ocb->offset == 0)
        render_text();

    if (ocb->offset >= (off_t)g_text_len) {
        _IO_SET_READ_NBYTES(ctp, 0);
        return _RESMGR_NPARTS(0);
    }

    avail = g_text_len - (size_t)ocb->offset;
    n = avail < (size_t)msg->i.nbytes ? avail : (size_t)msg->i.nbytes;
    SETIOV(ctp->iov, g_text + ocb->offset, n);
    ocb->offset += (off_t)n;
    _IO_SET_READ_NBYTES(ctp, (int)n);
    return _RESMGR_NPARTS(1);
}

static void *fw_resmgr_thread(void *unused)
{
    dispatch_t *dpp;
    resmgr_attr_t attr;
    resmgr_connect_funcs_t connect_funcs;
    resmgr_io_funcs_t io_funcs;
    iofunc_attr_t file_attr;
    dispatch_context_t *ctp;

    (void)unused;

    dpp = dispatch_create();
    if (dpp == NULL)
        return NULL;

    memset(&attr, 0, sizeof(attr));
    attr.nparts_max = 1;
    attr.msg_max_size = 2048;

    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect_funcs,
                     _RESMGR_IO_NFUNCS, &io_funcs);
    io_funcs.read = fw_io_read;
    iofunc_attr_init(&file_attr, S_IFREG | 0444, NULL, NULL);

    if (resmgr_attach(dpp, &attr, FW_RESMGR_PATH, _FTYPE_ANY, 0,
                      &connect_funcs, &io_funcs, &file_attr) == -1) {
        return NULL;
    }

    ctp = dispatch_context_alloc(dpp);
    if (ctp == NULL)
        return NULL;

    for (;;) {
        if (dispatch_block(ctp) == NULL)
            break;
        dispatch_handler(ctp);
    }
    return NULL;
}

int fw_resmgr_start(struct fw_rules *rules, pthread_mutex_t *lock)
{
    pthread_t tid;

    g_rules = rules;
    g_lock = lock;
    return pthread_create(&tid, NULL, fw_resmgr_thread, NULL) == 0 ? 0 : -1;
}

#endif /* __QNX__ / __QNXNTO__ */
