#pragma once
#include <stdbool.h>
#include <math.h>
#include <stdint.h>
static inline int16_t sensor_signed_word(const uint8_t *data) {
    return (int16_t)(((uint16_t)data[0]<<8)|data[1]);
}
static inline float sensor_thermistor_c(float volts,float reference,float series,float r25,float beta,bool to_ground) {
    if (volts<=0 || volts>=reference || series<=0 || r25<=0 || beta<=0) return NAN;
    float r=series*(to_ground ? volts/(reference-volts) : (reference-volts)/volts);
    return 1.0f/(1.0f/298.15f+logf(r/r25)/beta)-273.15f;
}
static inline float sensor_heading(float x,float y) {
    if (!isfinite(x) || !isfinite(y) || (x==0 && y==0)) return NAN;
    float degrees=atan2f(y,x)*180.0f/3.14159265f;
    if (degrees<0) degrees+=360;
    return degrees>=360 ? 0 : degrees;
}
