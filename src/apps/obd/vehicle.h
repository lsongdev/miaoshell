#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { RPM, Speed, Coolant, Intake, Load, Voltage, DashboardCount, MetricCount = 107 };

typedef struct {
    float value;
    uint32_t updated;
    uint8_t raw[8];
    bool valid;
} Reading;

static inline bool reading_fresh(const Reading *reading, uint32_t now)
{
    return reading->valid && (uint32_t)(now - reading->updated) < 15000;
}
