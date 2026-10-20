#include "motion.h"
#include "sensor_math.h"
#include "boards/board.h"
#include "esp_log.h"
#include <string.h>
#include <float.h>
esp_err_t motion_bus_init(motion_bus_t *bus) {
    if (I2C_SDA < 0 || I2C_SCL < 0) return ESP_ERR_NOT_SUPPORTED;
    i2c_config_t cfg={.mode=I2C_MODE_MASTER,.sda_io_num=I2C_SDA,.scl_io_num=I2C_SCL,
        .sda_pullup_en=GPIO_PULLUP_ENABLE,.scl_pullup_en=GPIO_PULLUP_ENABLE,
        .master.clk_speed=100000};
    *bus=I2C_NUM_0;
    esp_err_t e=i2c_param_config(*bus,&cfg);
    if (e==ESP_OK) e=i2c_driver_install(*bus,I2C_MODE_MASTER,0,0,0);
    return e;
}
static esp_err_t probe(motion_bus_t bus,uint8_t address) {
    i2c_cmd_handle_t cmd=i2c_cmd_link_create();
    if (!cmd) return ESP_ERR_NO_MEM;
    i2c_master_start(cmd); i2c_master_write_byte(cmd,address<<1,true); i2c_master_stop(cmd);
    esp_err_t e=i2c_master_cmd_begin(bus,cmd,pdMS_TO_TICKS(10));
    i2c_cmd_link_delete(cmd); return e;
}
void motion_bus_diagnose(motion_bus_t bus) {
    for (uint8_t address=8;address<0x78;address++)
        if (probe(bus,address)==ESP_OK) ESP_LOGI("i2c","Responder: 0x%02x",address);
}
static bool read_reg(motion_device_t device,uint8_t reg,uint8_t *data,size_t n) {
    return i2c_master_write_read_device(device.bus,device.address,&reg,1,data,n,pdMS_TO_TICKS(10))==ESP_OK;
}
static bool write_reg(motion_device_t device,uint8_t reg,uint8_t value) {
    uint8_t bytes[]={reg,value};
    return i2c_master_write_to_device(device.bus,device.address,bytes,2,pdMS_TO_TICKS(10))==ESP_OK;
}
esp_err_t imu_init(imu_t *s,motion_bus_t bus,uint32_t now) {
    memset(s,0,sizeof(*s));
    for (uint8_t address=0x68;address<=0x69;address++) {
        if (probe(bus,address)!=ESP_OK) continue;
        s->device=(motion_device_t){.bus=bus,.address=address};
        uint8_t id;
        if (read_reg(s->device,0x75,&id,1) && id==0x68) break;
        s->device.address=0;
    }
    if (!s->device.address) return ESP_ERR_NOT_FOUND;
    const uint8_t regs[]={0x6b,0x6c,0x1a,0x19,0x1b,0x1c},values[]={1,0,4,19,0,0};
    for (size_t i=0;i<sizeof(regs);i++) if (!write_reg(s->device,regs[i],values[i])) {
        s->device.address=0; return ESP_FAIL;
    }
    s->sampled=now; return ESP_OK;
}
void imu_update(imu_t *s,uint32_t now) {
    if (!s->device.address || now-s->sampled<50) return;
    s->sampled=now; uint8_t data[14]; s->valid=read_reg(s->device,0x3b,data,sizeof(data));
    if (!s->valid) return;
    for (int i=0;i<3;i++) {
        s->acceleration[i]=sensor_signed_word(data+i*2)/16384.0f;
        s->raw_rotation[i]=sensor_signed_word(data+8+i*2)/131.0f;
        s->rotation[i]=s->raw_rotation[i]-s->bias[i];
    }
}
bool imu_zero(imu_t *s) {
    if (!s->valid) return false;
    for (int i=0;i<3;i++) { s->bias[i]=s->raw_rotation[i]; s->rotation[i]=0; } return true;
}
esp_err_t compass_init(compass_t *s,motion_bus_t bus,uint32_t now) {
    memset(s,0,sizeof(*s));
    if (probe(bus,0x1e)!=ESP_OK) return ESP_ERR_NOT_FOUND;
    s->device=(motion_device_t){.bus=bus,.address=0x1e};
    uint8_t id[3];
    if (!read_reg(s->device,0x0a,id,3) || memcmp(id,"H43",3) ||
        !write_reg(s->device,0,0x70) || !write_reg(s->device,1,0x20) || !write_reg(s->device,2,0)) {
        s->device.address=0; return ESP_FAIL;
    }
    s->sampled=now; return ESP_OK;
}
void compass_update(compass_t *s,uint32_t now) {
    if (!s->device.address || now-s->sampled<100) return;
    s->sampled=now; uint8_t status,data[6];
    if (!read_reg(s->device,9,&status,1)) { s->valid=false; return; }
    if (!(status&1)) return;
    s->valid=read_reg(s->device,3,data,6); if (!s->valid) return;
    int16_t values[]={sensor_signed_word(data),sensor_signed_word(data+4),sensor_signed_word(data+2)};
    for (int i=0;i<3;i++) if (values[i]==-4096) { s->valid=false; return; }
    for (int i=0;i<3;i++) {
        float raw=values[i]*100.0f/(i==2 ? 980.0f : 1100.0f);
        if (s->calibrating) { s->low[i]=fminf(s->low[i],raw); s->high[i]=fmaxf(s->high[i],raw); }
        s->field[i]=raw-s->offsets[i];
    }
    if (s->calibrating) s->samples++;
    s->heading=sensor_heading(s->field[0],s->field[1]); s->valid=isfinite(s->heading);
}
void compass_calibration_start(compass_t *s) {
    if (!s->device.address) return;
    for (int i=0;i<3;i++) { s->low[i]=FLT_MAX; s->high[i]=-FLT_MAX; }
    s->samples=0; s->calibrating=true;
}
bool compass_calibration_finish(compass_t *s) {
    if (!s->calibrating || s->samples<20 || s->high[0]-s->low[0]<10 || s->high[1]-s->low[1]<10) return false;
    for (int i=0;i<3;i++) s->offsets[i]=(s->low[i]+s->high[i])/2;
    s->calibrating=false; s->calibrated=true; s->valid=false; return true;
}
void compass_calibration_cancel(compass_t *s) { s->calibrating=false; }
