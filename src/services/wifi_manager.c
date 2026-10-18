#include "wifi_manager.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_system.h"
#include "esp_log.h"
#include "nvs.h"
#if __has_include(<WifiConfig.h>)
#include <WifiConfig.h>
#else
#include <WifiConfig.example.h>
#endif
static const char *TAG="wifi";
typedef enum { CMD_JOIN, CMD_SCAN, CMD_PAUSE, CMD_RESUME, CMD_FORGET, CMD_SUSPEND,
               EVT_START, EVT_ASSOC, EVT_IP, EVT_LOST_IP, EVT_DOWN, EVT_SCAN } kind_t;
typedef struct {
    kind_t kind;
    wifi_credentials_t credentials;
    uint32_t ip, generation;
    int reason;
    bool suspended;
} message_t;
static QueueHandle_t queue;
static SemaphoreHandle_t lock;
static atomic_bool overflow;
static atomic_uint seen_generation;
static atomic_uint suspend_sequence;
static unsigned driver_generation=1;
static esp_netif_t *station;
static wifi_snapshot_t published;
/* All following state belongs to the Wi-Fi task, never to callbacks/UI. */
static wifi_snapshot_t view;
static wifi_credentials_t current, saved;
static bool candidate, seed_disabled, scan_pending;
static bool resume_enabled;
static uint32_t now_ms(void) { return (uint32_t)(esp_timer_get_time()/1000); }
static esp_err_t start_radio(void) {
    wifi_init_config_t cfg=WIFI_INIT_CONFIG_DEFAULT();
    esp_err_t e=esp_wifi_init(&cfg);
    if (e!=ESP_OK) return e;
    e=esp_wifi_set_storage(WIFI_STORAGE_RAM);
    if (e==ESP_OK) e=esp_wifi_set_mode(WIFI_MODE_STA);
    if (e==ESP_OK) e=esp_wifi_start();
    if (e==ESP_OK) e=esp_wifi_set_ps(WIFI_PS_NONE);
    if (e!=ESP_OK) { esp_wifi_stop(); esp_wifi_deinit(); }
    return e;
}
static void event(void *arg, esp_event_base_t base, int32_t id, void *data) {
    (void)arg;
    message_t m={0};
    if (base==WIFI_EVENT) {
        switch (id) {
        case WIFI_EVENT_STA_START: m.kind=EVT_START; atomic_fetch_add(&seen_generation,1); break;
        case WIFI_EVENT_STA_CONNECTED: m.kind=EVT_ASSOC; break;
        case WIFI_EVENT_STA_DISCONNECTED:
            m.kind=EVT_DOWN; m.reason=((wifi_event_sta_disconnected_t *)data)->reason; break;
        case WIFI_EVENT_SCAN_DONE: m.kind=EVT_SCAN; m.reason=((wifi_event_sta_scan_done_t *)data)->status; break;
        default: return;
        }
    } else if (id==IP_EVENT_STA_GOT_IP) {
        m.kind=EVT_IP; m.ip=((ip_event_got_ip_t *)data)->ip_info.ip.addr;
    } else if (id==IP_EVENT_STA_LOST_IP) m.kind=EVT_LOST_IP;
    else return;
    m.generation=atomic_load(&seen_generation);
    if (xQueueSend(queue,&m,0)!=pdTRUE) atomic_store(&overflow,true);
}
static esp_err_t store(const wifi_credentials_t *c) {
    nvs_handle_t h;
    esp_err_t e=nvs_open("wifi",NVS_READWRITE,&h);
    if (e!=ESP_OK) return e;
    e=nvs_set_blob(h,"network",c,sizeof(*c));
    if (e==ESP_OK) e=nvs_commit(h);
    nvs_close(h); return e;
}
static void load(void) {
    nvs_handle_t h;
    if (nvs_open("wifi",NVS_READONLY,&h)!=ESP_OK) return;
    uint8_t disabled=0;
    if (nvs_get_u8(h,"seed_off",&disabled)==ESP_OK) seed_disabled=disabled!=0;
    size_t n=sizeof(saved);
    esp_err_t e=nvs_get_blob(h,"network",&saved,&n);
    if (e!=ESP_OK || n!=sizeof(saved) || !wifi_credentials_valid(&saved)) {
        memset(&saved,0,sizeof(saved));
        n=sizeof(saved.ssid);
        e=nvs_get_str(h,"ssid",saved.ssid,&n);
        n=sizeof(saved.password);
        esp_err_t pass=nvs_get_str(h,"password",saved.password,&n);
        if (e!=ESP_OK || (pass!=ESP_OK && pass!=ESP_ERR_NVS_NOT_FOUND) || !wifi_credentials_valid(&saved))
            memset(&saved,0,sizeof(saved));
    }
    nvs_close(h);
}
static net_error_t classify(int reason) {
    switch (reason) {
    case WIFI_REASON_NO_AP_FOUND:
        return NET_ERROR_NO_AP;
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_HANDSHAKE_TIMEOUT: return NET_ERROR_AUTH;
    default: return NET_ERROR_LINK;
    }
}
static void collect_scan(bool success) {
    wifi_network_t next[WIFI_MAX_NETWORKS]={0}; size_t count=0;
    uint16_t total=0;
    if (success && esp_wifi_scan_get_ap_num(&total)!=ESP_OK) success=false;
    wifi_ap_record_t *records=NULL;
    if (success && total) {
        records=calloc(total,sizeof(*records));
        if (!records) { success=false; view.last_error=ESP_ERR_NO_MEM; }
        else if (esp_wifi_scan_get_ap_records(&total,records)!=ESP_OK) success=false;
    }
    for (uint16_t i=0; success && i<total; ++i) {
        wifi_ap_record_t ap=records[i];
        if (!ap.ssid[0]) continue;
        char ssid[33]; memcpy(ssid,ap.ssid,32); ssid[32]=0;
        wifi_network_t network={0};
        wifi_network_t *n=&network;
        memcpy(n->ssid,ssid,sizeof(ssid)); n->rssi=ap.rssi;
        n->secured=ap.authmode!=WIFI_AUTH_OPEN;
        n->personal=ap.authmode==WIFI_AUTH_OPEN || ap.authmode==WIFI_AUTH_WPA_PSK ||
            ap.authmode==WIFI_AUTH_WPA2_PSK || ap.authmode==WIFI_AUTH_WPA_WPA2_PSK ||
            ap.authmode==WIFI_AUTH_WPA3_PSK || ap.authmode==WIFI_AUTH_WPA2_WPA3_PSK;
        wifi_network_add(next,&count,n);
    }
    free(records);
    esp_wifi_clear_ap_list();
    if (success) { memcpy(view.networks,next,sizeof(next)); view.count=count; }
    wifi_policy_scan_done(&view.policy,success,now_ms());
}
static void actions(void) {
    unsigned a;
    /* Actions may produce immediate follow-up state transitions, e.g. disconnect
       when already offline. Cap work per iteration to avoid spinning on errors. */
    for (int i=0; i<4 && (a=wifi_policy_actions(&view.policy)); ++i) {
        if (a&NET_ACT_CANCEL_SCAN) { esp_wifi_scan_stop(); esp_wifi_clear_ap_list(); }
        if (a&NET_ACT_RESTART) {
            esp_err_t e=esp_wifi_stop();
            if (e==ESP_OK || e==ESP_ERR_WIFI_NOT_STARTED) {
                e=esp_wifi_start();
                if (e==ESP_OK) driver_generation++;
            }
            view.last_error=e;
            if (e!=ESP_OK) { view.policy.state=NET_FAILED; view.policy.error=NET_ERROR_DRIVER; }
            continue;
        }
        if (a&NET_ACT_DISCONNECT) {
            esp_err_t e=esp_wifi_disconnect();
            if (e==ESP_ERR_WIFI_NOT_CONNECT || e==ESP_ERR_WIFI_NOT_STARTED)
                wifi_policy_disconnected(&view.policy,NET_ERROR_NONE,now_ms(),0);
            else if (e!=ESP_OK) { view.last_error=e; wifi_policy_driver_failed(&view.policy,now_ms()); }
        }
        if (a&NET_ACT_CONNECT) {
            wifi_config_t config={0};
            memcpy(config.sta.ssid,current.ssid,strlen(current.ssid));
            memcpy(config.sta.password,current.password,strlen(current.password));
            config.sta.scan_method=WIFI_ALL_CHANNEL_SCAN;
            config.sta.sort_method=WIFI_CONNECT_AP_BY_SIGNAL;
            config.sta.threshold.authmode=current.password[0] ? WIFI_AUTH_WPA_PSK : WIFI_AUTH_OPEN;
            config.sta.pmf_cfg.capable=true;
            config.sta.sae_pwe_h2e=WPA3_SAE_PWE_BOTH;
            esp_err_t e=esp_wifi_set_config(WIFI_IF_STA,&config);
            if (e==ESP_OK) e=esp_wifi_connect();
            view.last_error=e;
            if (e!=ESP_OK) wifi_policy_driver_failed(&view.policy,now_ms());
        }
        if (a&NET_ACT_SCAN) {
            wifi_scan_config_t config={0};
            config.scan_time.active.min=30; config.scan_time.active.max=120;
            esp_err_t e=esp_wifi_scan_start(&config,false);
            view.last_error=e;
            if (e!=ESP_OK) wifi_policy_scan_done(&view.policy,false,now_ms());
        }
    }
}
static void handle(const message_t *m, uint32_t now) {
    /* Wi-Fi events from before a driver restart cannot affect the new attempt.
       START events form an ordered barrier in the default ESP event loop. */
    if (m->kind>=EVT_START && m->generation!=driver_generation) return;
    if (view.suspended && m->kind!=CMD_SUSPEND) return;
    switch (m->kind) {
    case CMD_SUSPEND:
        view.suspend_request=m->generation;
        if (m->suspended==view.suspended) return;
        if (m->suspended) {
            if (view.policy.scanning) esp_wifi_scan_stop();
            esp_wifi_clear_ap_list();
            view.last_error=esp_wifi_stop();
            if (view.last_error==ESP_OK || view.last_error==ESP_ERR_WIFI_NOT_STARTED) {
                view.last_error=esp_wifi_deinit();
                if (view.last_error==ESP_OK) {
                    resume_enabled=view.policy.enabled;
                    view.policy=(wifi_policy_t){0};
                    view.suspended=true;
                } else esp_wifi_start();
            }
        } else {
            view.last_error=start_radio();
            if (view.last_error==ESP_OK) {
                driver_generation++;
                view.suspended=false;
                if (resume_enabled && wifi_credentials_valid(&current)) wifi_policy_join(&view.policy,now);
            }
        }
        break;
    case CMD_JOIN:
        current=m->credentials; candidate=true; view.save_failed=false;
        wifi_policy_join(&view.policy,now); break;
    case CMD_SCAN: scan_pending=true; wifi_policy_scan(&view.policy,now); break;
    case CMD_PAUSE: wifi_policy_pause(&view.policy,now); break;
    case CMD_RESUME:
        if (wifi_credentials_valid(&current)) wifi_policy_join(&view.policy,now);
        else if (wifi_credentials_valid(&saved)) { current=saved; wifi_policy_join(&view.policy,now); }
        break;
    case CMD_FORGET: {
        /* Commit the deletion before dropping the working connection. */
        nvs_handle_t h; esp_err_t e=nvs_open("wifi",NVS_READWRITE,&h);
        if (e==ESP_OK) {
            const char *keys[]={"network","ssid","password"};
            for (size_t i=0;i<3 && e==ESP_OK;i++) {
                e=nvs_erase_key(h,keys[i]); if (e==ESP_ERR_NVS_NOT_FOUND) e=ESP_OK;
            }
            if (e==ESP_OK) e=nvs_set_u8(h,"seed_off",1);
            if (e==ESP_OK) e=nvs_commit(h);
            nvs_close(h);
        }
        view.last_error=e; view.save_failed=e!=ESP_OK;
        if (e==ESP_OK) {
            wifi_policy_pause(&view.policy,now); memset(&saved,0,sizeof(saved));
            memset(&current,0,sizeof(current)); candidate=false; seed_disabled=true;
        }
        break;
    }
    case EVT_START: wifi_policy_started(&view.policy,now); break;
    case EVT_ASSOC: wifi_policy_associated(&view.policy,now); break;
    case EVT_IP: {
        wifi_ap_record_t ap; esp_netif_ip_info_t info;
        if (esp_wifi_sta_get_ap_info(&ap)!=ESP_OK ||
            strncmp((const char *)ap.ssid,current.ssid,32) ||
            esp_netif_get_ip_info(station,&info)!=ESP_OK || info.ip.addr!=m->ip || !m->ip) break;
        wifi_policy_got_ip(&view.policy);
        if (view.policy.state!=NET_ONLINE) break;
        esp_ip4_addr_t ip={.addr=m->ip}; snprintf(view.ip,sizeof(view.ip),IPSTR,IP2STR(&ip));
        if (candidate) {
            esp_err_t e=store(&current); view.last_error=e; view.save_failed=e!=ESP_OK;
            if (e==ESP_OK) saved=current;
            candidate=e!=ESP_OK;
        }
        ESP_LOGI(TAG,"IP=%s",view.ip); break;
    }
    case EVT_LOST_IP: {
        esp_netif_ip_info_t lost_info;
        if (view.policy.state==NET_ONLINE &&
            (esp_netif_get_ip_info(station,&lost_info)!=ESP_OK || !lost_info.ip.addr)) {
            view.policy.state=NET_DHCP; view.policy.deadline=now+WIFI_DHCP_TIMEOUT_MS;
        }
        break;
    }
    case EVT_DOWN:
        view.reason=m->reason;
        ESP_LOGW(TAG,"Disconnected: reason=%d",m->reason);
        wifi_policy_disconnected(&view.policy,classify(m->reason),now,esp_random()); break;
    case EVT_SCAN:
        if (view.policy.scanning) collect_scan(m->reason==0);
        else esp_wifi_clear_ap_list();
        break;
    }
}
static void publish(void) {
    if (scan_pending && !view.policy.scanning && !view.policy.scan_requested) {
        view.scan_revision++;
        scan_pending=false;
    }
    memcpy(view.saved_ssid,saved.ssid,sizeof(view.saved_ssid));
    memcpy(view.active_ssid,current.ssid,sizeof(view.active_ssid));
    view.rssi=-127;
    if (view.policy.state==NET_ONLINE) {
        wifi_ap_record_t ap;
        if (esp_wifi_sta_get_ap_info(&ap)==ESP_OK) view.rssi=ap.rssi;
    } else view.ip[0]=0;
    xSemaphoreTake(lock,portMAX_DELAY); published=view; xSemaphoreGive(lock);
}
static void task(void *arg) {
    (void)arg;
    load();
    if (wifi_credentials_valid(&saved)) { current=saved; wifi_policy_join(&view.policy,now_ms()); }
    else if (!seed_disabled && wifi_credentials_set(&current,XIAOMIAO_WIFI_SSID,XIAOMIAO_WIFI_PASSWORD)) {
        candidate=true; wifi_policy_join(&view.policy,now_ms());
    }
    for (;;) {
        actions(); publish();
        message_t m;
        if (xQueueReceive(queue,&m,pdMS_TO_TICKS(100))==pdTRUE) handle(&m,now_ms());
        if (atomic_exchange(&overflow,false) && !view.suspended) {
            ESP_LOGE(TAG,"Event queue overflow; recovering driver");
            wifi_policy_driver_failed(&view.policy,now_ms());
        }
        if (!view.suspended) wifi_policy_tick(&view.policy,now_ms());
    }
}
esp_err_t wifi_manager_init(void) {
    queue=xQueueCreate(32,sizeof(message_t)); lock=xSemaphoreCreateMutex();
    if (!queue || !lock) return ESP_ERR_NO_MEM;
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    station=esp_netif_create_default_wifi_sta();
    if (!station) return ESP_ERR_NO_MEM;
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT,ESP_EVENT_ANY_ID,event,NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT,IP_EVENT_STA_GOT_IP,event,NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT,IP_EVENT_STA_LOST_IP,event,NULL));
    ESP_ERROR_CHECK(start_radio());
    return xTaskCreate(task,"wifi_manager",6144,NULL,5,NULL)==pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}
void wifi_manager_snapshot(wifi_snapshot_t *out) {
    if (!out) return;
    xSemaphoreTake(lock,portMAX_DELAY); *out=published; xSemaphoreGive(lock);
}
static bool command(kind_t kind) {
    message_t m={.kind=kind}; return queue && xQueueSend(queue,&m,0)==pdTRUE;
}
bool wifi_manager_join(const char *ssid, const char *password) {
    message_t m={.kind=CMD_JOIN};
    return wifi_credentials_set(&m.credentials,ssid,password) && queue && xQueueSend(queue,&m,0)==pdTRUE;
}
bool wifi_manager_scan(void) { return command(CMD_SCAN); }
bool wifi_manager_pause(void) { return command(CMD_PAUSE); }
bool wifi_manager_resume(void) { return command(CMD_RESUME); }
bool wifi_manager_forget(void) { return command(CMD_FORGET); }
uint32_t wifi_manager_suspend(bool suspended) {
    uint32_t id=atomic_fetch_add(&suspend_sequence,1)+1;
    if (!id) id=atomic_fetch_add(&suspend_sequence,1)+1;
    message_t m={.kind=CMD_SUSPEND,.suspended=suspended,.generation=id};
    return queue && xQueueSend(queue,&m,pdMS_TO_TICKS(1000))==pdTRUE ? id : 0;
}
