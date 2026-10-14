#include "wifi_policy.h"
#include <string.h>
_Static_assert(sizeof(wifi_credentials_t) == 97, "Legacy NVS blob layout");
static bool due(uint32_t now, uint32_t deadline) { return (int32_t)(now-deadline)>=0; }
bool wifi_credentials_valid(const wifi_credentials_t *c) {
    if (!c || !memchr(c->ssid,0,sizeof(c->ssid)) || !c->ssid[0] ||
        !memchr(c->password,0,sizeof(c->password))) return false;
    size_t n = strlen(c->password);
    return n == 0 || (n >= 8 && n <= 63);
}
bool wifi_credentials_set(wifi_credentials_t *c, const char *ssid, const char *password) {
    if (!c || !ssid || !password || strlen(ssid)>32 || strlen(password)>63) return false;
    wifi_credentials_t next = {0};
    memcpy(next.ssid,ssid,strlen(ssid)); memcpy(next.password,password,strlen(password));
    if (!wifi_credentials_valid(&next)) return false;
    *c = next; return true;
}
void wifi_network_add(wifi_network_t networks[WIFI_MAX_NETWORKS], size_t *count, const wifi_network_t *ap) {
    if (!ap->ssid[0] || !memchr(ap->ssid,0,sizeof(ap->ssid))) return;
    size_t slot=*count;
    for (size_t j=0;j<*count;j++) {
        if (!strcmp(networks[j].ssid,ap->ssid) && networks[j].secured==ap->secured &&
            networks[j].personal==ap->personal) { slot=j; break; }
    }
    if (slot<*count && ap->rssi<=networks[slot].rssi) return;
    if (slot==*count) {
        if (*count<WIFI_MAX_NETWORKS) (*count)++;
        else { slot=*count-1; if (ap->rssi<=networks[slot].rssi) return; }
    }
    networks[slot]=*ap;
    while (slot && networks[slot].rssi>networks[slot-1].rssi) {
        wifi_network_t tmp=networks[slot-1]; networks[slot-1]=networks[slot]; networks[slot]=tmp; slot--;
    }
}
static void connect_now(wifi_policy_t *p, uint32_t now) {
    p->state=NET_CONNECTING; p->deadline=now+WIFI_CONNECT_TIMEOUT_MS;
    p->actions |= NET_ACT_CONNECT;
}
static void scan_if_ready(wifi_policy_t *p, uint32_t now) {
    if (!p->scan_requested || p->scanning || p->state==NET_CONNECTING ||
        p->state==NET_DHCP || p->state==NET_STOPPING || p->state==NET_RECOVERING) return;
    p->scan_requested=false; p->scanning=true; p->scan_failed=false;
    p->scan_deadline=now+WIFI_SCAN_TIMEOUT_MS; p->actions|=NET_ACT_SCAN;
}
static void stop(wifi_policy_t *p, uint32_t now) {
    p->state=NET_STOPPING;
    /* Let an in-flight scan finish before disconnecting. This also prevents a
       cancelled scan-done event from being consumed as a later scan result. */
    p->deadline=p->scanning ? p->scan_deadline+2000 : now+2000;
    if (!p->scanning) p->actions|=NET_ACT_DISCONNECT;
}
void wifi_policy_join(wifi_policy_t *p, uint32_t now) {
    p->enabled=true; p->failures=0; p->auth_failures=0; p->error=NET_ERROR_NONE; p->scan_requested=false;
    if (p->state==NET_STOPPING || p->state==NET_RECOVERING) return;
    if (p->state==NET_CONNECTING || p->state==NET_DHCP || p->state==NET_ONLINE || p->scanning) stop(p,now);
    else connect_now(p,now);
}
void wifi_policy_pause(wifi_policy_t *p, uint32_t now) {
    p->enabled=false; p->scan_requested=false; p->error=NET_ERROR_NONE;
    if (p->state==NET_STOPPING || p->state==NET_RECOVERING) return;
    if (p->state==NET_CONNECTING || p->state==NET_DHCP || p->state==NET_ONLINE || p->scanning) stop(p,now);
    else p->state=NET_IDLE;
}
void wifi_policy_scan(wifi_policy_t *p, uint32_t now) {
    if (!p->scanning) p->scan_requested=true;
    scan_if_ready(p,now);
}
void wifi_policy_scan_done(wifi_policy_t *p, bool success, uint32_t now) {
    if (!p->scanning) return;
    p->scanning=false; p->scan_failed=!success;
    if (p->state==NET_STOPPING) {
        p->deadline=now+2000; p->actions|=NET_ACT_DISCONNECT;
    } else wifi_policy_tick(p,now);
}
void wifi_policy_associated(wifi_policy_t *p, uint32_t now) {
    if (p->enabled && p->state==NET_CONNECTING) {
        p->state=NET_DHCP; p->deadline=now+WIFI_DHCP_TIMEOUT_MS;
    }
}
void wifi_policy_got_ip(wifi_policy_t *p) {
    if (p->enabled && (p->state==NET_CONNECTING || p->state==NET_DHCP)) {
        p->state=NET_ONLINE; p->failures=0; p->auth_failures=0; p->error=NET_ERROR_NONE;
    }
}
void wifi_policy_disconnected(wifi_policy_t *p, net_error_t error, uint32_t now, uint32_t jitter) {
    if (p->state==NET_RECOVERING) return;
    if (p->state==NET_STOPPING) {
        if (p->scanning) return;
        p->state=NET_IDLE;
        if (p->enabled) {
            if (p->error==NET_ERROR_CONNECT_TIMEOUT || p->error==NET_ERROR_DHCP) {
                wifi_policy_disconnected(p,p->error,now,jitter); return;
            }
            connect_now(p,now);
        }
        return;
    }
    if (!p->enabled) { p->state=NET_IDLE; return; }
    /* Duplicate disconnect events must not accelerate retry or exhaust auth budget. */
    if (p->state==NET_BACKOFF || p->state==NET_FAILED) return;
    p->error=error;
    if (p->failures<6) p->failures++;
    if (error==NET_ERROR_AUTH) p->auth_failures++;
    else p->auth_failures=0;
    if (error==NET_ERROR_AUTH && p->auth_failures>=3) { p->state=NET_FAILED; return; }
    p->retry_ms=(1000u << (p->failures ? p->failures-1 : 0)) + jitter%501;
    if (p->retry_ms>30000) p->retry_ms=30000;
    p->state=NET_BACKOFF; p->deadline=now+p->retry_ms;
    scan_if_ready(p,now);
}
void wifi_policy_tick(wifi_policy_t *p, uint32_t now) {
    if (p->scanning && due(now,p->scan_deadline)) {
        p->scanning=false; p->scan_failed=true; p->actions|=NET_ACT_CANCEL_SCAN;
        /* A hung scan needs a driver restart to prevent late scan-done from being
           mistaken for the next scan. STA_START is the restart barrier. */
        p->state=NET_RECOVERING; p->actions|=NET_ACT_RESTART; return;
    }
    if ((p->state==NET_CONNECTING || p->state==NET_DHCP) && due(now,p->deadline)) {
        p->error=p->state==NET_DHCP ? NET_ERROR_DHCP : NET_ERROR_CONNECT_TIMEOUT;
        stop(p,now);
    } else if (p->state==NET_STOPPING && due(now,p->deadline)) {
        p->state=NET_RECOVERING; p->actions|=NET_ACT_RESTART;
    }
    scan_if_ready(p,now);
    if (p->state==NET_BACKOFF && p->enabled && !p->scanning && due(now,p->deadline)) connect_now(p,now);
}
void wifi_policy_driver_failed(wifi_policy_t *p, uint32_t now) {
    p->actions=NET_ACT_RESTART;
    if (p->scanning) { p->actions|=NET_ACT_CANCEL_SCAN; p->scan_failed=true; }
    p->error=NET_ERROR_DRIVER; p->scanning=false;
    p->state=NET_RECOVERING; p->deadline=now+2000;
}
void wifi_policy_started(wifi_policy_t *p, uint32_t now) {
    if (p->state!=NET_RECOVERING) return;
    p->state=NET_IDLE;
    if (p->enabled) wifi_policy_disconnected(p,NET_ERROR_DRIVER,now,0);
    else scan_if_ready(p,now);
}
unsigned wifi_policy_actions(wifi_policy_t *p) { unsigned a=p->actions; p->actions=0; return a; }
const char *wifi_policy_note(const wifi_policy_t *p) {
    switch (p->state) {
    case NET_CONNECTING: return "Connecting...";
    case NET_DHCP: return "Getting IP...";
    case NET_ONLINE: return "Connected";
    case NET_STOPPING: return "Disconnecting...";
    case NET_RECOVERING: return "Wi-Fi recovering...";
    case NET_FAILED: return p->error==NET_ERROR_AUTH ? "Check password; retry" : "Driver failed; retry";
    case NET_BACKOFF:
        switch (p->error) {
        case NET_ERROR_NO_AP: return "AP missing; retrying";
        case NET_ERROR_AUTH: return "Auth failed; retrying";
        case NET_ERROR_DHCP: return "IP timeout; retrying";
        case NET_ERROR_CONNECT_TIMEOUT: return "Join timeout; retrying";
        case NET_ERROR_DRIVER: return "Driver error; retrying";
        default: return "Link lost; retrying";
        }
    default: return "Wi-Fi paused";
    }
}
