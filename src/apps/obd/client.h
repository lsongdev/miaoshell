#pragma once
#include "vehicle.h"

typedef struct {
    char host[64];
    uint16_t port;
} obd_endpoint_t;

typedef enum {
    OBD_STOPPED, OBD_WAIT_WIFI, OBD_CONNECTING, OBD_INITIALIZING,
    OBD_DISCOVERING, OBD_READY, OBD_NO_DATA, OBD_RETRYING,
} obd_status_t;

typedef enum {
    OBD_SUPPORT_UNKNOWN, OBD_SUPPORT_YES, OBD_SUPPORT_NO,
} obd_support_t;

typedef struct {
    uint8_t bits[(MetricCount + 7) / 8];
} obd_watch_t;

static inline void obd_watch_add(obd_watch_t *watch, unsigned index)
{
    watch->bits[index / 8] |= 1u << (index % 8);
}

static inline bool obd_watch_contains(const obd_watch_t *watch, unsigned index)
{
    return (watch->bits[index / 8] & (1u << (index % 8))) != 0;
}

typedef struct {
    obd_status_t status;
    uint8_t support[MetricCount];
    Reading readings[MetricCount];
} obd_snapshot_t;

/* Call from the UI task. The worker owns all socket operations. */
bool obd_client_start(const obd_endpoint_t *endpoint, bool wifi_online);
void obd_client_stop(void);
/* Replaces the subscription. NULL pauses live PID queries. */
void obd_client_watch(bool wifi_online, const obd_watch_t *watch);
void obd_client_snapshot(obd_snapshot_t *out);
