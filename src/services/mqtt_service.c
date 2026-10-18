#include "mqtt_service.h"
#include <string.h>
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "mqtt_client.h"
#include "nvs.h"
static QueueHandle_t queue;
static SemaphoreHandle_t lock;
static mqtt_snapshot_t status;
typedef enum { MQTT_CMD_CONNECT, MQTT_CMD_DISCONNECT, MQTT_CMD_PUBLISH } command_t;
typedef struct { command_t command; mqtt_settings_t settings; } request_t;
static void note(const char *text,int running,int connected) {
    xSemaphoreTake(lock,portMAX_DELAY);
    snprintf(status.note,sizeof(status.note),"%s",text);
    if (running>=0) status.running=running;
    if (connected>=0) status.connected=connected;
    xSemaphoreGive(lock);
}
void mqtt_settings_default(mqtt_settings_t *c) {
    memset(c,0,sizeof(*c)); strcpy(c->host,"broker.emqx.io"); c->port=1883;
    strcpy(c->topic,"test"); strcpy(c->message,"hi");
}
bool mqtt_settings_valid(const mqtt_settings_t *c) {
    if (!c || !memchr(c->host,0,sizeof(c->host)) || !memchr(c->username,0,sizeof(c->username)) ||
        !memchr(c->password,0,sizeof(c->password)) || !memchr(c->topic,0,sizeof(c->topic)) ||
        !memchr(c->message,0,sizeof(c->message)) || !c->host[0] || !c->port) return false;
    for (const char *p=c->host;*p;p++) if (!((*p>='a' && *p<='z') || (*p>='A' && *p<='Z') ||
        (*p>='0' && *p<='9') || *p=='.' || *p=='-')) return false;
    return !strchr(c->topic,'+') && !strchr(c->topic,'#');
}
esp_err_t mqtt_settings_load(mqtt_settings_t *c) {
    mqtt_settings_default(c); nvs_handle_t h;
    esp_err_t e=nvs_open("mqtt",NVS_READONLY,&h); if (e!=ESP_OK) return e;
    mqtt_settings_t next; size_t n=sizeof(next);
    e=nvs_get_blob(h,"form_c1",&next,&n);
    if (e==ESP_OK && n==sizeof(next) && mqtt_settings_valid(&next)) *c=next;
    else {
        /* Read the Arduino form without overwriting defaults on malformed keys. */
        const char *keys[]={"host","user","password","pub","message"};
        char *fields[]={c->host,c->username,c->password,c->topic,c->message};
        size_t lengths[]={sizeof(c->host),sizeof(c->username),sizeof(c->password),sizeof(c->topic),sizeof(c->message)};
        for (size_t i=0;i<5;i++) { char value[129]; n=lengths[i];
            if (nvs_get_str(h,keys[i],value,&n)==ESP_OK) memcpy(fields[i],value,n);
        }
        uint16_t port; if (nvs_get_u16(h,"port",&port)==ESP_OK) c->port=port;
        if (!mqtt_settings_valid(c)) mqtt_settings_default(c);
    }
    nvs_close(h); return ESP_OK;
}
esp_err_t mqtt_settings_save(const mqtt_settings_t *c) {
    if (!mqtt_settings_valid(c)) return ESP_ERR_INVALID_ARG;
    nvs_handle_t h; esp_err_t e=nvs_open("mqtt",NVS_READWRITE,&h); if (e!=ESP_OK) return e;
    e=nvs_set_blob(h,"form_c1",c,sizeof(*c)); if (e==ESP_OK) e=nvs_commit(h);
    nvs_close(h); return e;
}
static void event(void *arg,esp_event_base_t base,int32_t id,void *data) {
    (void)arg; (void)base;
    esp_mqtt_event_handle_t e=data;
    switch (id) {
    case MQTT_EVENT_CONNECTED: note("Connected",1,1); break;
    case MQTT_EVENT_DISCONNECTED: note("Offline; reconnecting...",1,0); break;
    case MQTT_EVENT_PUBLISHED: note("Publish acknowledged",-1,-1); break;
    case MQTT_EVENT_ERROR:
        if (e->error_handle && e->error_handle->error_type==MQTT_ERROR_TYPE_CONNECTION_REFUSED)
            note("Broker rejected connection",-1,0);
        else note("Network error; retrying",-1,0);
        break;
    default: break;
    }
}
static void task(void *arg) {
    (void)arg; esp_mqtt_client_handle_t client=NULL;
    mqtt_settings_t settings; request_t request;
    for (;;) {
        if (xQueueReceive(queue,&request,portMAX_DELAY)!=pdTRUE) continue;
        if (request.command==MQTT_CMD_DISCONNECT || request.command==MQTT_CMD_CONNECT) {
            if (client) { esp_mqtt_client_stop(client); esp_mqtt_client_destroy(client); client=NULL; }
            note("Disconnected",0,0);
        }
        if (request.command==MQTT_CMD_CONNECT) {
            settings=request.settings;
            esp_mqtt_client_config_t cfg={
                .host=settings.host,.port=settings.port,.transport=MQTT_TRANSPORT_OVER_TCP,
                .username=settings.username[0] ? settings.username : NULL,
                .password=settings.password[0] ? settings.password : NULL,
                .protocol_ver=MQTT_PROTOCOL_V_3_1_1,.keepalive=30,
                .network_timeout_ms=5000,.reconnect_timeout_ms=5000};
            client=esp_mqtt_client_init(&cfg);
            if (!client) { note("MQTT allocation failed",0,0); continue; }
            esp_err_t e=esp_mqtt_client_register_event(client,ESP_EVENT_ANY_ID,event,NULL);
            note("Connecting...",1,0);
            if (e==ESP_OK) e=esp_mqtt_client_start(client);
            if (e!=ESP_OK) { esp_mqtt_client_destroy(client); client=NULL; note("MQTT start failed",0,0); }
        } else if (request.command==MQTT_CMD_PUBLISH) {
            mqtt_snapshot_t snap; mqtt_service_snapshot(&snap);
            if (!client || !snap.connected) { note("Connect MQTT first",-1,-1); continue; }
            /* This Arduino SDK predates the outbox limit config. The owner
               task is the only publisher, so bound admission explicitly. */
            size_t bytes=strlen(request.settings.topic)+strlen(request.settings.message)+16;
            if (esp_mqtt_client_get_outbox_size(client)+bytes>8192) {
                note("Publish queue full",-1,-1); continue;
            }
            note("Waiting for publish ACK",-1,-1);
            int id=esp_mqtt_client_enqueue(client,request.settings.topic,request.settings.message,0,1,0,true);
            if (id<0) note("Publish queue full",-1,-1);
        }
    }
}
esp_err_t mqtt_service_init(void) {
    queue=xQueueCreate(4,sizeof(request_t)); lock=xSemaphoreCreateMutex();
    if (!queue || !lock) goto failed;
    note("Disconnected",0,0);
    if (xTaskCreate(task,"mqtt_service",6144,NULL,4,NULL)==pdPASS) return ESP_OK;
failed:
    if (queue) { vQueueDelete(queue); queue=NULL; }
    if (lock) { vSemaphoreDelete(lock); lock=NULL; }
    return ESP_ERR_NO_MEM;
}
void mqtt_service_snapshot(mqtt_snapshot_t *out) {
    xSemaphoreTake(lock,portMAX_DELAY); *out=status; xSemaphoreGive(lock);
}
bool mqtt_service_connect(const mqtt_settings_t *c) {
    if (!mqtt_settings_valid(c)) return false;
    request_t r={.command=MQTT_CMD_CONNECT,.settings=*c}; return xQueueSend(queue,&r,0)==pdTRUE;
}
bool mqtt_service_disconnect(void) {
    request_t r={.command=MQTT_CMD_DISCONNECT}; return xQueueSend(queue,&r,0)==pdTRUE;
}
bool mqtt_service_publish(const char *topic,const char *message) {
    if (!topic || !message || !topic[0] || strlen(topic)>96 || strlen(message)>128 || strchr(topic,'+') || strchr(topic,'#')) return false;
    request_t r={.command=MQTT_CMD_PUBLISH}; strcpy(r.settings.topic,topic); strcpy(r.settings.message,message);
    return xQueueSend(queue,&r,0)==pdTRUE;
}
