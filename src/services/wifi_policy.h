#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif
#define WIFI_MAX_NETWORKS 24
#define WIFI_CONNECT_TIMEOUT_MS 15000u
#define WIFI_DHCP_TIMEOUT_MS 15000u
#define WIFI_SCAN_TIMEOUT_MS 12000u

typedef struct { char ssid[33]; char password[64]; } wifi_credentials_t;
typedef struct { char ssid[33]; int rssi; bool secured, personal; } wifi_network_t;
void wifi_network_add(wifi_network_t networks[WIFI_MAX_NETWORKS], size_t *count, const wifi_network_t *ap);
typedef enum { NET_IDLE, NET_CONNECTING, NET_DHCP, NET_ONLINE, NET_BACKOFF,
               NET_FAILED, NET_STOPPING, NET_RECOVERING } net_state_t;
typedef enum { NET_ERROR_NONE, NET_ERROR_NO_AP, NET_ERROR_AUTH, NET_ERROR_LINK,
               NET_ERROR_CONNECT_TIMEOUT, NET_ERROR_DHCP, NET_ERROR_DRIVER } net_error_t;
enum { NET_ACT_CONNECT=1, NET_ACT_DISCONNECT=2, NET_ACT_SCAN=4,
       NET_ACT_CANCEL_SCAN=8, NET_ACT_RESTART=16 };
typedef struct {
    net_state_t state;
    net_error_t error;
    bool enabled, scan_requested, scanning, scan_failed;
    uint8_t failures, auth_failures;
    uint32_t deadline, scan_deadline, retry_ms;
    unsigned actions;
} wifi_policy_t;
bool wifi_credentials_valid(const wifi_credentials_t *c);
bool wifi_credentials_set(wifi_credentials_t *c, const char *ssid, const char *password);
void wifi_policy_join(wifi_policy_t *p, uint32_t now);
void wifi_policy_pause(wifi_policy_t *p, uint32_t now);
void wifi_policy_scan(wifi_policy_t *p, uint32_t now);
void wifi_policy_scan_done(wifi_policy_t *p, bool success, uint32_t now);
void wifi_policy_associated(wifi_policy_t *p, uint32_t now);
void wifi_policy_got_ip(wifi_policy_t *p);
void wifi_policy_disconnected(wifi_policy_t *p, net_error_t error, uint32_t now, uint32_t jitter);
void wifi_policy_tick(wifi_policy_t *p, uint32_t now);
void wifi_policy_driver_failed(wifi_policy_t *p, uint32_t now);
void wifi_policy_started(wifi_policy_t *p, uint32_t now);
unsigned wifi_policy_actions(wifi_policy_t *p);
const char *wifi_policy_note(const wifi_policy_t *p);

#ifdef __cplusplus
}
#endif
