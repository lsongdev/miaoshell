#include "obd_protocol.h"
#include <ctype.h>


static int hex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    c = toupper((unsigned char)c);
    return c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

bool obd_payload(const char *response, uint8_t pid, uint8_t *data, size_t length) {
    if (length > 8) return false;
    while (*response) {
        uint8_t bytes[32];
        size_t count = 0;
        int high = -1;
        bool good = true;
        while (*response && *response != '\r' && *response != '\n' && *response != '>') {
            char c = *response++;
            if (c == ' ' || c == '\t') continue;
            int n = hex(c);
            if (n < 0) { good = false; continue; }
            if (high < 0) high = n;
            else {
                if (count < sizeof(bytes)) bytes[count++] = (high << 4) | n;
                else good = false;
                high = -1;
            }
        }
        if (good && high < 0 && count >= length + 2 && bytes[0] == 0x41 && bytes[1] == pid) {
            for (size_t i = 0; i < length; ++i) data[i] = bytes[i + 2];
            return true;
        }
        if (*response) ++response;
    }
    return false;
}
bool obd_supported(const uint8_t bitmap[4], uint8_t base, uint8_t pid) {
    const int bit = (int)pid - base - 1;
    return bit >= 0 && bit < 32 && (bitmap[bit / 8] & (0x80 >> (bit % 8)));
}

#include <stdio.h>
#include <string.h>
const MetricDefinition metric_definitions[MetricCount] = {
#include "obd_metrics.inc"
};
static uint32_t word(const uint8_t *b) { return (uint32_t)b[0] * 256 + b[1]; }
static float trim(uint8_t a) { return a * (100.0f / 128) - 100; }
int obd_metric_index(uint8_t pid) {
    for (int i = 0; i < MetricCount; ++i) if (metric_definitions[i].pid == pid) return i;
    return -1;
}
bool obd_decode_data(const MetricDefinition *d, const uint8_t *b, size_t length, Reading *r) {
    if (length < d->size) return false;
    float v = b[0];
    switch (d->kind) {
        case OBD_SCALAR: {
            uint32_t n = 0;
            for (unsigned i = 0; i < d->width; ++i) n = (n << 8) | b[d->offset + i];
            v = d->is_signed ? (int16_t)n : (float)n;
            v = v * d->factor + d->bias;
            break;
        }
        case OBD_MONITOR: v = b[0] & 127; break;
        case OBD_MONITOR_CYCLE: {
            unsigned count = 0;
            for (unsigned bit = 0; bit < 3; ++bit)
                if ((b[1] & (1 << bit)) && (b[1] & (0x10 << bit))) ++count;
            uint8_t relevant = b[1] & 8 ? 0xEB : 0xFF;
            for (unsigned bit = 0; bit < 8; ++bit)
                if ((relevant & b[2] & b[3]) & (1 << bit)) ++count;
            v = count;
            break;
        }
        case OBD_DTC: v = word(b); break;
        case OBD_AUX: v = b[0] & 1; break;
        case OBD_O2_LAYOUT: {
            v = 0; for (unsigned i = 0; i < 8; ++i) if (b[0] & (1 << i)) ++v;
            break;
        }
        case OBD_TORQUE: v = (int)b[0] - 125; break;
        case OBD_FUEL_RATE: v = word(b) / 50.0f; break;
        case OBD_MAF_SENSORS:
            if (!(b[0] & 3)) return false;
            v = word(b + ((b[0] & 1) ? 1 : 3)) / 32.0f; break;
        case OBD_TEMP_SENSORS:
            if (!(b[0] & 3)) return false;
            v = (int)b[(b[0] & 1) ? 1 : 2] - 40; break;
        case OBD_O2_NARROW: v = b[0] / 200.0f; break;
        case OBD_O2_VOLTAGE: case OBD_O2_CURRENT: v = word(b) / 32768.0f; break;
        case OBD_BANK_TRIM: v = trim(b[0]); break;
        default: break;
    }
    r->value = v;
    memset(r->raw, 0, sizeof(r->raw));
    memcpy(r->raw, b, d->size);
    return true;
}
bool obd_reading(const char *response, unsigned index, Reading *reading) {
    if (index >= MetricCount) return false;
    const MetricDefinition *d = &metric_definitions[index];
    uint8_t data[8];
    return obd_payload(response, d->pid, data, d->size) && obd_decode_data(d, data, d->size, reading);
}
bool obd_decode(const char *response, uint8_t pid, float *value) {
    int index = obd_metric_index(pid);
    Reading reading = {0};
    if (index < 0 || !obd_reading(response, index, &reading)) return false;
    *value = reading.value;
    return true;
}
static const char *fuel_status(unsigned code) {
    switch (code) {
        case 0: return "Not reported";
        case 1: return "Open loop / cold";
        case 2: return "Closed loop";
        case 4: return "Open loop / load";
        case 8: return "Open loop / fault";
        case 16: return "Closed loop / fault";
        default: return "Unknown";
    }
}
void obd_details(unsigned index, const Reading *r, char *out, size_t size) {
    const MetricDefinition *d = &metric_definitions[index];
    const uint8_t *b = r->raw;
    out[0] = 0;
    switch (d->kind) {
        case OBD_MONITOR: snprintf(out, size, "MIL %s / %u DTC / %s", b[0] & 128 ? "ON" : "OFF", b[0] & 127, b[1] & 8 ? "diesel" : "spark"); break;
        case OBD_MONITOR_CYCLE: snprintf(out, size, "%.0f incomplete tests", r->value); break;
        case OBD_DTC: {
            const char system[] = "PCBU";
            if (word(b)) snprintf(out, size, "%c%01X%01X%02X", system[b[0] >> 6], (b[0] >> 4) & 3, b[0] & 15, b[1]);
            else snprintf(out, size, "No freeze-frame DTC");
            break;
        }
        case OBD_FUEL_STATUS: snprintf(out, size, "1: %s / 2: %s", fuel_status(b[0]), fuel_status(b[1])); break;
        case OBD_AIR_STATUS: {
            const char *name = b[0] == 1 ? "Upstream catalyst" : b[0] == 2 ? "Downstream catalyst" : b[0] == 4 ? "Off / atmosphere" : b[0] == 8 ? "Diagnostic pump" : "Unknown";
            snprintf(out, size, "%s", name); break;
        }
        case OBD_STANDARD: {
            const char *names[] = {"Unknown", "OBD-II CARB", "OBD EPA", "OBD + OBD-II", "OBD-I", "Not OBD compliant", "EOBD", "EOBD + OBD-II", "EOBD + OBD", "EOBD + OBD + OBD-II", "JOBD", "JOBD + OBD-II", "JOBD + EOBD", "JOBD + EOBD + OBD-II"};
            snprintf(out, size, "%s (code %u)", b[0] < 14 ? names[b[0]] : "OBD standard", b[0]); break;
        }
        case OBD_FUEL_TYPE: {
            const char *names[] = {"Unavailable", "Gasoline", "Methanol", "Ethanol", "Diesel", "LPG", "CNG", "Propane", "Electric", "Bifuel gasoline", "Bifuel methanol", "Bifuel ethanol", "Bifuel LPG", "Bifuel CNG", "Bifuel propane", "Bifuel electric", "Bifuel electric/ICE", "Hybrid gasoline", "Hybrid ethanol", "Hybrid diesel", "Hybrid electric", "Hybrid electric/ICE", "Hybrid regenerative", "Bifuel diesel"};
            snprintf(out, size, "%s", b[0] < 24 ? names[b[0]] : "Unknown fuel type"); break;
        }
        case OBD_AUX: snprintf(out, size, "PTO %s", b[0] & 1 ? "active" : "inactive"); break;
        case OBD_O2_LAYOUT: {
            if (!b[0]) snprintf(out, size, "No sensors reported");
            unsigned per_bank = d->pid == 0x13 ? 4 : 2;
            size_t used = 0;
            for (unsigned bit = 0; bit < 8; ++bit) if (b[0] & (1 << bit)) {
                int n = snprintf(out + used, size - used, "B%uS%u ", bit / per_bank + 1, bit % per_bank + 1);
                if (n < 0 || (size_t)n >= size - used) break;
                used += n;
            }
            break;
        }
        case OBD_O2_NARROW:
            if (b[1] != 255) snprintf(out, size, "Fuel trim %+.1f %%", trim(b[1]));
            else snprintf(out, size, "Trim not available");
            break;
        case OBD_O2_VOLTAGE: snprintf(out, size, "O2 voltage %.3f V", word(b + 2) / 8192.0f); break;
        case OBD_O2_CURRENT: snprintf(out, size, "O2 current %+.2f mA", word(b + 2) / 256.0f - 128); break;
        case OBD_BANK_TRIM: snprintf(out, size, "Other bank %+.1f %%", trim(b[1])); break;
        case OBD_TORQUE: snprintf(out, size, "Points: %d / %d / %d / %d %%", (int)b[1]-125, (int)b[2]-125, (int)b[3]-125, (int)b[4]-125); break;
        case OBD_FUEL_RATE: snprintf(out, size, "Vehicle %.2f g/s", word(b + 2) / 50.0f); break;
        case OBD_MAXIMUM: snprintf(out, size, "O2: %u V / %u mA; MAP: %u kPa", b[1], b[2], b[3]*10); break;
        case OBD_MAF_SENSORS:
            if ((b[0] & 3) == 3) snprintf(out, size, "A: %.2f / B: %.2f g/s", word(b + 1) / 32.0f, word(b + 3) / 32.0f);
            else snprintf(out, size, "Sensor %s", b[0] & 1 ? "A" : "B");
            break;
        case OBD_TEMP_SENSORS:
            if ((b[0] & 3) == 3) snprintf(out, size, "1: %d / 2: %d C", (int)b[1]-40, (int)b[2]-40);
            else snprintf(out, size, "Sensor %s", b[0] & 1 ? "1" : "2");
            break;
        default: break;
    }
}
