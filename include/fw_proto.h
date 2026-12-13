/*
 * fw_proto.h - FleetWatch RT wire protocol.
 *
 * Shared by the watchdog daemon (fleetwatchd) and the vehicle clients.
 * The same structures travel over QNX native message passing (MsgSend /
 * MsgReceive) on a QNX 8.0 target and over POSIX message queues in the
 * host build used for development and automated tests.
 *
 * FleetWatch RT - HACK-BLACKSITE / GlobalTrackExpress
 * QNX Global Hackathon 2026 - Automotive & Mobility
 */
#ifndef FW_PROTO_H
#define FW_PROTO_H

#include <stdint.h>

#define FW_MAX_VEHICLES   32
#define FW_NAME_LEN       24

/* Message types (first field of every message). */
enum fw_msg_type {
    FW_MSG_REGISTER = 1,  /* vehicle -> daemon : announce id + period     */
    FW_MSG_SAMPLE   = 2,  /* vehicle -> daemon : one telemetry sample     */
    FW_MSG_QUERY    = 3,  /* client  -> daemon : request status snapshot  */
    FW_MSG_REPLY    = 4,  /* daemon  -> client : status snapshot          */
    FW_MSG_PULSE_TICK = 5 /* internal: watchdog timer tick (QNX pulse)    */
};

/* Telemetry sample produced by a vehicle unit. */
struct fw_sample {
    uint32_t type;            /* FW_MSG_SAMPLE                              */
    uint32_t vehicle_id;
    uint64_t seq;             /* per-vehicle sequence number                */
    int64_t  send_mono_ns;    /* sender CLOCK_MONOTONIC timestamp (ns)      */
    int32_t  speed_kmh_x10;   /* speed, 0.1 km/h units                      */
    int32_t  temp_c_x10;      /* coolant/cargo temperature, 0.1 C units     */
    int32_t  lat_e7;          /* latitude  * 1e7                            */
    int32_t  lon_e7;          /* longitude * 1e7                            */
};

struct fw_register {
    uint32_t type;            /* FW_MSG_REGISTER                            */
    uint32_t vehicle_id;
    uint32_t period_ms;       /* promised reporting period                  */
    uint32_t deadline_ms;     /* watchdog deadline (miss => alert)          */
    char     name[FW_NAME_LEN];
};

struct fw_query {
    uint32_t type;            /* FW_MSG_QUERY                               */
    uint32_t reply_id;        /* POSIX backend: id of the caller's reply
                                 queue. QNX backend: unused - the reply
                                 goes to the MsgReceive receive-id.        */
};

/* Per-vehicle status row inside a reply snapshot. */
struct fw_vehicle_status {
    uint32_t vehicle_id;
    uint32_t period_ms;
    uint32_t deadline_ms;
    uint64_t samples;
    uint64_t missed;          /* deadline misses observed                   */
    int64_t  last_seen_ago_ms;/* time since last sample                     */
    int64_t  max_jitter_us;   /* worst |actual - expected| arrival jitter   */
    uint32_t alert;           /* 1 while the vehicle is in alert state      */
    char     name[FW_NAME_LEN];
};

struct fw_reply {
    uint32_t type;            /* FW_MSG_REPLY                               */
    uint32_t count;
    uint64_t alerts_total;
    struct fw_vehicle_status vehicles[FW_MAX_VEHICLES];
};

/* Largest message in the protocol (used for buffers / queue sizing). */
union fw_msg {
    uint32_t type;
    struct fw_sample   sample;
    struct fw_register reg;
    struct fw_query    query;
    struct fw_reply    reply;
};

#define FW_MSG_MAX_SIZE ((uint32_t)sizeof(union fw_msg))

#endif /* FW_PROTO_H */
