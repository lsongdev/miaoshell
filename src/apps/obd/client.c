#include "client.h"
#include "endpoint.h"
#include "obd_protocol.h"
#include "hal/hardware.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/netdb.h"
#include "lwip/sockets.h"

static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static bool running, requested, wifi_online;
static obd_watch_t watch;
static obd_endpoint_t endpoint;
static obd_snapshot_t snapshot;

static bool active(bool require_wifi, obd_watch_t *subscription)
{
    portENTER_CRITICAL(&lock);
    bool result = requested && (!require_wifi || wifi_online);
    if (subscription) *subscription = watch;
    portEXIT_CRITICAL(&lock);
    return result;
}

static void publish(obd_snapshot_t *state, obd_status_t status)
{
    state->status = status;
    portENTER_CRITICAL(&lock);
    if (requested) snapshot = *state;
    portEXIT_CRITICAL(&lock);
}

static void wait_ms(uint32_t duration, bool require_wifi)
{
    uint32_t start = hardware_millis();
    while (hardware_millis() - start < duration && active(require_wifi, NULL))
        vTaskDelay(pdMS_TO_TICKS(20) + 1);
}

static bool socket_ready(int fd, bool writing, uint32_t start, uint32_t timeout)
{
    while (active(true, NULL) && hardware_millis() - start < timeout) {
        fd_set set;
        FD_ZERO(&set);
        FD_SET(fd, &set);
        struct timeval interval = {.tv_usec = 50000};
        int result = select(fd + 1, writing ? NULL : &set, writing ? &set : NULL, NULL, &interval);
        if (result > 0) return true;
        if (result < 0 && errno != EINTR) break;
    }
    return false;
}

static int adapter_connect(const obd_endpoint_t *target)
{
    char port[6];
    snprintf(port, sizeof(port), "%u", target->port);
    struct addrinfo hints = {.ai_family = AF_INET, .ai_socktype = SOCK_STREAM};
    struct addrinfo *addresses;
    if (getaddrinfo(target->host, port, &hints, &addresses) != 0) return -1;

    int fd = -1;
    uint32_t start = hardware_millis();
    for (struct addrinfo *addr = addresses; addr && active(true, NULL); addr = addr->ai_next) {
        fd = socket(addr->ai_family, addr->ai_socktype, addr->ai_protocol);
        if (fd < 0) continue;
        if (fcntl(fd, F_SETFL, O_NONBLOCK) == 0) {
            if (connect(fd, addr->ai_addr, addr->ai_addrlen) == 0) break;
            if (errno == EINPROGRESS && socket_ready(fd, true, start, 3000)) {
                int error;
                socklen_t length = sizeof(error);
                if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &length) == 0 && !error) break;
            }
        }
        close(fd);
        fd = -1;
    }
    freeaddrinfo(addresses);
    return fd;
}

/* Finish one prompt-delimited exchange. A lost prompt or oversized response
   ends the session so a late reply cannot be matched to the next PID. */
enum { ResponseSize = 1024 };

static bool exchange(int fd, const char *command, char response[ResponseSize], uint32_t timeout)
{
    char request[8];
    size_t length = (size_t)snprintf(request, sizeof(request), "%s\r", command);
    uint32_t start = hardware_millis();
    for (size_t sent = 0; sent < length;) {
        if (!socket_ready(fd, true, start, timeout)) return false;
        int n = send(fd, request + sent, length - sent, 0);
        if (n > 0) sent += n;
        else if (!n || (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) return false;
    }
    size_t used = 0;
    bool nonempty = false;
    while (socket_ready(fd, false, start, timeout)) {
        char chunk[128];
        int n = recv(fd, chunk, sizeof(chunk), 0);
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) continue;
        if (n <= 0) return false;
        for (int i = 0; i < n; ++i) {
            char c = chunk[i];
            if (c == '>') {
                if (nonempty) {
                    response[used] = 0;
                    return true;
                }
                used = 0;
            } else {
                if (used == ResponseSize - 1) return false;
                response[used++] = c;
                nonempty |= !isspace((unsigned char)c);
            }
        }
    }
    return false;
}

static bool query_pid(int fd, uint8_t pid, char response[ResponseSize], uint32_t timeout)
{
    static const char hex[] = "0123456789ABCDEF";
    const char command[] = {'0', '1', hex[pid >> 4], hex[pid & 0x0f], 0};
    return exchange(fd, command, response, timeout);
}

static bool initialize(int fd, char response[ResponseSize], obd_snapshot_t *state)
{
    publish(state, OBD_INITIALIZING);
    if (!exchange(fd, "ATZ", response, 5000) || !strstr(response, "ELM")) return false;
    const char *commands[] = {"ATE0", "ATL0", "ATS1", "ATH0", "ATCAF1", "ATSP0"};
    for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); ++i)
        if (!exchange(fd, commands[i], response, 2500) || !strstr(response, "OK")) return false;

    publish(state, OBD_DISCOVERING);
    uint8_t support[MetricCount] = {0};
    for (unsigned base = 0; base <= 0xE0; base += 0x20) {
        uint8_t bits[4];
        if (!query_pid(fd, base, response, 30000)) return false;
        /* A missing bitmap leaves that group and later groups unconfirmed. */
        if (!obd_payload(response, base, bits, sizeof(bits))) break;
        bool more = bits[3] & 1;
        for (unsigned i = 0; i < MetricCount; ++i) {
            unsigned pid = metric_definitions[i].pid;
            if (pid > base && (!more || pid <= base + 32))
                support[i] = obd_supported(bits, base, pid) ? OBD_SUPPORT_YES : OBD_SUPPORT_NO;
        }
        if (!more) break;
    }
    memcpy(state->support, support, sizeof(support));
    return true;
}

static void poll_metrics(int fd, char response[ResponseSize], obd_snapshot_t *state)
{
    obd_watch_t previous = {0}, interest;
    unsigned next = 0;
    uint32_t last[MetricCount] = {0};
    publish(state, OBD_READY);
    while (active(true, &interest)) {
        uint32_t now = hardware_millis();
        if (memcmp(&previous, &interest, sizeof(interest)) != 0) {
            for (unsigned i = 0; i < MetricCount; ++i)
                if (obd_watch_contains(&interest, i) && !obd_watch_contains(&previous, i))
                    last[i] = now - 1000;
            previous = interest;
        }

        int index = -1;
        for (unsigned n = 0; n < MetricCount; ++n) {
            unsigned i = (next + n) % MetricCount;
            if (state->support[i] == OBD_SUPPORT_YES && obd_watch_contains(&interest, i) &&
                now - last[i] >= (i < Coolant ? 200u : 1000u)) {
                index = i;
                next = (i + 1) % MetricCount;
                break;
            }
        }
        if (index >= 0) {
            if (!query_pid(fd, metric_definitions[index].pid, response, 2500)) return;
            Reading *reading = &state->readings[index];
            reading->valid = obd_reading(response, index, reading);
            reading->updated = hardware_millis();
            last[index] = reading->updated;
            bool any = false;
            for (unsigned i = 0; i < MetricCount; ++i)
                any |= obd_watch_contains(&interest, i) && reading_fresh(&state->readings[i], reading->updated);
            publish(state, any ? OBD_READY : OBD_NO_DATA);
        } else {
            /* Detect a peer close without issuing an extra PID query. */
            char idle[32];
            int n = recv(fd, idle, sizeof(idle), 0);
            if (n == 0 || (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR))
                return;
            vTaskDelay(pdMS_TO_TICKS(20) + 1);
        }
    }
}

static void run(void *unused)
{
    (void)unused;
    obd_endpoint_t target = endpoint;
    static obd_snapshot_t state;
    memset(&state, 0, sizeof(state));
    char response[ResponseSize];
    while (active(false, NULL)) {
        if (!active(true, NULL)) {
            publish(&state, OBD_WAIT_WIFI);
            wait_ms(250, false);
            continue;
        }
        publish(&state, OBD_CONNECTING);
        int fd = adapter_connect(&target);
        if (fd >= 0) {
            /* Some Wi-Fi bridges send a greeting before accepting commands. */
            uint32_t start = hardware_millis();
            char greeting[128];
            while (socket_ready(fd, false, start, 200))
                if (recv(fd, greeting, sizeof(greeting), 0) <= 0) break;
            if (initialize(fd, response, &state)) poll_metrics(fd, response, &state);
            close(fd);
        }
        memset(state.readings, 0, sizeof(state.readings));
        if (active(true, NULL)) {
            publish(&state, OBD_RETRYING);
            wait_ms(1500, true);
        }
    }

    portENTER_CRITICAL(&lock);
    running = false;
    portEXIT_CRITICAL(&lock);
    vTaskDelete(NULL);
}

bool obd_client_start(const obd_endpoint_t *target, bool online)
{
    if (!target || !target->port || !memchr(target->host, 0, sizeof(target->host)) ||
        !endpoint_host_valid(target->host)) return false;
    portENTER_CRITICAL(&lock);
    if (running) {
        portEXIT_CRITICAL(&lock);
        return false;
    }
    running = requested = true;
    wifi_online = online;
    watch = (obd_watch_t){0};
    endpoint = *target;
    snapshot = (obd_snapshot_t){.status = online ? OBD_CONNECTING : OBD_WAIT_WIFI};
    portEXIT_CRITICAL(&lock);
    if (xTaskCreate(run, "obd", 6144, NULL, 1, NULL) == pdPASS) return true;
    portENTER_CRITICAL(&lock);
    requested = running = false;
    snapshot.status = OBD_STOPPED;
    portEXIT_CRITICAL(&lock);
    return false;
}

void obd_client_stop(void)
{
    portENTER_CRITICAL(&lock);
    requested = false;
    snapshot = (obd_snapshot_t){0};
    portEXIT_CRITICAL(&lock);
}

void obd_client_watch(bool online, const obd_watch_t *subscription)
{
    portENTER_CRITICAL(&lock);
    wifi_online = online;
    watch = subscription ? *subscription : (obd_watch_t){0};
    portEXIT_CRITICAL(&lock);
}

void obd_client_snapshot(obd_snapshot_t *out)
{
    portENTER_CRITICAL(&lock);
    *out = snapshot;
    portEXIT_CRITICAL(&lock);
}
