#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "vehicle.h"

typedef enum {
    OBD_SCALAR, OBD_MONITOR, OBD_DTC, OBD_FUEL_STATUS, OBD_AIR_STATUS,
    OBD_STANDARD, OBD_AUX, OBD_MONITOR_CYCLE, OBD_FUEL_TYPE, OBD_O2_LAYOUT,
    OBD_TORQUE, OBD_FUEL_RATE, OBD_MAXIMUM, OBD_MAF_SENSORS, OBD_TEMP_SENSORS,
    OBD_O2_NARROW, OBD_O2_VOLTAGE, OBD_O2_CURRENT, OBD_BANK_TRIM
} ObdKind;
typedef struct {
    uint8_t pid, size;
    const char *name, *unit, *group;
    ObdKind kind;
    uint8_t offset, width, is_signed, precision;
    float factor, bias;
} MetricDefinition;
extern const MetricDefinition metric_definitions[MetricCount];
int obd_metric_index(uint8_t pid);
/* Headerless CAF1 Mode 01 replies. Select first complete matching ECU response. */
bool obd_payload(const char *response, uint8_t pid, uint8_t *data, size_t length);
bool obd_decode_data(const MetricDefinition *def, const uint8_t *data, size_t length, Reading *reading);
bool obd_decode(const char *response, uint8_t pid, float *value);
bool obd_reading(const char *response, unsigned index, Reading *reading);
bool obd_supported(const uint8_t bitmap[4], uint8_t base, uint8_t pid);
void obd_details(unsigned index, const Reading *reading, char *out, size_t capacity);
