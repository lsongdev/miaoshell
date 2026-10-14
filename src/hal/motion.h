#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "driver/i2c.h"

#ifdef __cplusplus
extern "C" {
#endif
typedef i2c_port_t motion_bus_t;
typedef struct { i2c_port_t bus; uint8_t address; } motion_device_t;
/* Optional sensors remain outside the menu until hardware is verified.
   Call these APIs from a single task; every device owns its calibration. */
typedef struct {
    motion_device_t device;
    bool valid;
    float acceleration[3],rotation[3],raw_rotation[3],bias[3];
    uint32_t sampled;
} imu_t;
typedef struct {
    motion_device_t device;
    bool valid,calibrating,calibrated;
    float field[3],heading,low[3],high[3],offsets[3];
    uint32_t sampled,samples;
} compass_t;
esp_err_t motion_bus_init(motion_bus_t *bus);
void motion_bus_diagnose(motion_bus_t bus);
esp_err_t imu_init(imu_t *sensor,motion_bus_t bus,uint32_t now);
void imu_update(imu_t *sensor,uint32_t now);
bool imu_zero(imu_t *sensor);
esp_err_t compass_init(compass_t *sensor,motion_bus_t bus,uint32_t now);
void compass_update(compass_t *sensor,uint32_t now);
void compass_calibration_start(compass_t *sensor);
bool compass_calibration_finish(compass_t *sensor);
void compass_calibration_cancel(compass_t *sensor);

#ifdef __cplusplus
}
#endif
