#pragma once
#include "wifi_policy.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    wifi_policy_t policy;
    wifi_network_t networks[WIFI_MAX_NETWORKS];
    size_t count;
    uint32_t scan_revision; /* Advances when a requested scan finishes, including errors. */
    char saved_ssid[33], active_ssid[33], ip[16];
    int rssi, reason;
    esp_err_t last_error;
    bool save_failed;
} wifi_snapshot_t;
/* Initialize once at boot. Commands return true when queued, not when completed.
   Snapshots own all their strings and scan records; callers may keep a copy. */
esp_err_t wifi_manager_init(void);
void wifi_manager_snapshot(wifi_snapshot_t *out);
bool wifi_manager_join(const char *ssid, const char *password);
bool wifi_manager_scan(void);
bool wifi_manager_pause(void);
bool wifi_manager_resume(void);
bool wifi_manager_forget(void);

#ifdef __cplusplus
}
#endif
