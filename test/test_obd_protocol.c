#include "obd_protocol.h"
#include "endpoint.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    assert(endpoint_host_valid("192.168.2.111"));
    assert(endpoint_host_valid("obd-server.local"));
    assert(!endpoint_host_valid("999.1.1.1"));
    assert(!endpoint_host_valid("192.168.1"));
    assert(!endpoint_host_valid("http://192.168.2.111"));
    assert(!endpoint_host_valid("host:35000"));
    assert(!endpoint_host_valid("-host.local"));
    assert(!endpoint_host_valid("host."));
    assert(!endpoint_host_valid("host name"));
    float value = -999;
    assert(obd_decode("010C\rSEARCHING...\r41 0C 1A F8\r>", 0x0C, &value));
    assert(fabsf(value - 1726) < 0.01f);
    assert(obd_decode("410d58\r", 0x0D, &value) && value == 88);
    assert(obd_decode("41 05 00", 0x05, &value) && value == -40);
    assert(obd_decode("41 0F FF", 0x0F, &value) && value == 215);
    assert(obd_decode("41 04 FF", 0x04, &value) && value == 100);
    assert(obd_decode("41 42 36 B0", 0x42, &value) && fabsf(value - 14) < 0.001f);
    assert(!obd_decode("NO DATA\r>", 0x0C, &value));
    assert(!obd_decode("41 0D 80", 0x0C, &value));
    assert(!obd_decode("41 0C FF\r41 0C AA", 0x0C, &value)); // No ECU mixing
    assert(!obd_decode("41 0C GG FF", 0x0C, &value));
    assert(!obd_decode("41 0C FFF", 0x0C, &value));
    assert(!obd_decode("7E8 04 41 0C 1A F8", 0x0C, &value)); // Wrong format
    assert(obd_decode("41 0C 00 00\r41 0C 1A F8", 0x0C, &value) && value == 0);
    assert(!obd_decode("7F 01 12", 0x0C, &value));
    Reading multi = {0};
    char detail[128];
    assert(obd_reading("41 24 80 00 40 00", obd_metric_index(0x24), &multi));
    assert(fabsf(multi.value - 1) < 0.0001f);
    obd_details(obd_metric_index(0x24), &multi, detail, sizeof(detail));
    assert(strstr(detail, "2.000 V"));
    assert(obd_reading("41 34 80 00 7F 00", obd_metric_index(0x34), &multi));
    obd_details(obd_metric_index(0x34), &multi, detail, sizeof(detail));
    assert(strstr(detail, "-1.00 mA"));
    assert(obd_reading("41 01 82 07 00 00", obd_metric_index(1), &multi));
    obd_details(obd_metric_index(1), &multi, detail, sizeof(detail));
    assert(multi.value == 2 && strstr(detail, "MIL ON / 2 DTC"));
    assert(!obd_reading("41 66 00 00 00 00 00", obd_metric_index(0x66), &multi));
    assert(obd_reading("41 66 02 00 00 04 00", obd_metric_index(0x66), &multi));
    assert(multi.value == 32);
    uint8_t bits[4] = {0x80, 0, 0, 1};
    assert(obd_supported(bits, 0, 1));
    assert(obd_supported(bits, 0, 32));
    assert(!obd_supported(bits, 0, 0));
    assert(!obd_supported(bits, 0, 33));
    assert(!obd_supported(bits, 0, 2));
    Reading reading = {.value = 0, .updated = UINT32_MAX - 100, .valid = true};
    assert(reading_fresh(&reading, 100)); // millis wraparound
    assert(!reading_fresh(&reading, 15000));
    reading.valid = false;
    assert(!reading_fresh(&reading, 100));
    puts("protocol and freshness tests passed");
}
