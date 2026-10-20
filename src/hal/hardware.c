#include "hardware.h"
#include "sensor_math.h"
#include <math.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include "BoardConfig.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/adc.h"
#include "esp_adc_cal.h"
#include "esp_timer.h"
#include "esp_sntp.h"
#if BOARD_LIMITED_INPUT
#include "ui/limited_input.h"
static limited_input_t limited;
#else
static const int pins[KEY_NONE]={
    [KEY_UP]=BUTTON_UP_PIN,[KEY_DOWN]=BUTTON_DOWN_PIN,[KEY_LEFT]=BUTTON_LEFT_PIN,
    [KEY_RIGHT]=BUTTON_RIGHT_PIN,[KEY_A]=BUTTON_A_PIN,[KEY_B]=BUTTON_B_PIN};
static input_t input;
#endif
#if BOARD_HAS_SENSORS || defined(BOARD_FOLOTOY)
static esp_adc_cal_characteristics_t calibration;
#endif
uint32_t hardware_millis(void) { return (uint32_t)(esp_timer_get_time()/1000); }
esp_err_t hardware_init(void) {
#if BOARD_LIMITED_INPUT
    limited_input_init(&limited);
#ifdef BOARD_FOLOTOY
    gpio_config_t cfg={.pin_bit_mask=1ULL << 0,.mode=GPIO_MODE_INPUT};
    ESP_ERROR_CHECK(gpio_config(&cfg));
    ESP_ERROR_CHECK(adc1_config_width(ADC_WIDTH_BIT_12));
    ESP_ERROR_CHECK(adc1_config_channel_atten(BUTTON_ADC_CHANNEL,ADC_ATTEN_DB_12));
    esp_adc_cal_characterize(ADC_UNIT_1,ADC_ATTEN_DB_12,ADC_WIDTH_BIT_12,1100,&calibration);
#else
#if BOARD_TWO_BUTTONS
    const int limited_pins[] = {BUTTON_NAV_PIN, BUTTON_OK_PIN};
#else
    const int limited_pins[] = {BUTTON_UP_PIN, BUTTON_DOWN_PIN, BUTTON_OK_PIN};
#endif
    for (unsigned i=0; i<sizeof(limited_pins)/sizeof(limited_pins[0]); i++) {
        gpio_config_t cfg={.pin_bit_mask=1ULL<<limited_pins[i],.mode=GPIO_MODE_INPUT,
            .pull_up_en=limited_pins[i]<34 ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE};
        ESP_ERROR_CHECK(gpio_config(&cfg));
    }
#endif
#else
    for (int i=0;i<KEY_NONE;i++) {
        gpio_config_t cfg={.pin_bit_mask=1ULL<<pins[i],.mode=GPIO_MODE_INPUT,
            .pull_up_en=pins[i]<34 ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE};
        ESP_ERROR_CHECK(gpio_config(&cfg));
    }
    input_init(&input);
    buttons_poll(hardware_millis(), NULL, NULL);
    ledc_timer_config_t timer={.speed_mode=LEDC_LOW_SPEED_MODE,.duty_resolution=LEDC_TIMER_8_BIT,
        .timer_num=LEDC_TIMER_0,.freq_hz=2000,.clk_cfg=LEDC_AUTO_CLK};
    ESP_ERROR_CHECK(ledc_timer_config(&timer));
    ledc_channel_config_t channel={.gpio_num=BUZZER_PIN,.speed_mode=LEDC_LOW_SPEED_MODE,
        .channel=LEDC_CHANNEL_0,.timer_sel=LEDC_TIMER_0,.duty=0};
    ESP_ERROR_CHECK(ledc_channel_config(&channel));
    ESP_ERROR_CHECK(adc1_config_width(ADC_WIDTH_BIT_12));
    ESP_ERROR_CHECK(adc1_config_channel_atten(LIGHT_CHANNEL,ADC_ATTEN_DB_12));
    ESP_ERROR_CHECK(adc1_config_channel_atten(THERMISTOR_CHANNEL,ADC_ATTEN_DB_12));
    esp_adc_cal_characterize(ADC_UNIT_1,ADC_ATTEN_DB_12,ADC_WIDTH_BIT_12,1100,&calibration);
#endif
    setenv("TZ","CST-8",1); tzset(); return ESP_OK;
}
extern int board_read_key(void);
void buttons_poll(uint32_t now, input_handler_t handler, void *user) {
#ifdef BOARD_FOLOTOY
    int raw=adc1_get_raw(BUTTON_ADC_CHANNEL);
    int mv=raw<0 ? -1 : (int)esp_adc_cal_raw_to_voltage(raw,&calibration);
    bool pressed[3]={mv>=0 && mv<150, mv>=150 && mv<447, mv>=447 && mv<1900};
    limited_input_update(&limited,pressed,now,handler,user);
#elif BOARD_LIMITED_INPUT
#if BOARD_TWO_BUTTONS
    bool pressed[3]={false,gpio_get_level(BUTTON_NAV_PIN)==0,gpio_get_level(BUTTON_OK_PIN)==0};
#else
    bool pressed[3]={gpio_get_level(BUTTON_UP_PIN)==0,gpio_get_level(BUTTON_DOWN_PIN)==0,
                     gpio_get_level(BUTTON_OK_PIN)==0};
#endif
    limited_input_update(&limited,pressed,now,handler,user);
#else
    bool pressed[KEY_NONE];
    for (int i=0;i<KEY_NONE;i++) pressed[i]=gpio_get_level(pins[i])==0;
    input_update(&input,pressed,now,handler,user);
#endif
    int c=board_read_key();
    if (handler) {
        const char *codes="udlreb";
        const char *at=c>0 ? strchr(codes,c) : NULL;
        if (at) handler((shell_key_t)(at-codes),false,user);
        if (c=='h') handler(KEY_B,true,user);
    }
}
#if !BOARD_LIMITED_INPUT
bool button_pressed(shell_key_t key) { return input_pressed(&input,key); }
int button_pin(shell_key_t key) { return (unsigned)key<KEY_NONE ? pins[key] : -1; }
#else
bool button_pressed(shell_key_t key) { return limited_input_pressed(&limited,key); }
int button_pin(shell_key_t key) {
#ifdef BOARD_FOLOTOY
    return key==KEY_UP || key==KEY_DOWN || key==KEY_A ? 0 : -1;
#elif BOARD_TWO_BUTTONS
    return key==KEY_DOWN ? BUTTON_NAV_PIN : key==KEY_A ? BUTTON_OK_PIN : -1;
#else
    return key==KEY_UP ? BUTTON_UP_PIN : key==KEY_DOWN ? BUTTON_DOWN_PIN : key==KEY_A ? BUTTON_OK_PIN : -1;
#endif
}
#endif
#if BOARD_HAS_BUZZER
static int requested_tone, applied_tone;
static bool alert_active;
static uint32_t alert_started;
void buzzer_tick(uint32_t now) {
    uint32_t elapsed=now-alert_started;
    if (alert_active && elapsed>=3000) alert_active=false;
    int frequency=alert_active ? (elapsed%500<200 ? 2000 : 0) : requested_tone;
    if (frequency==applied_tone) return;
    applied_tone=frequency;
    if (!frequency) { ledc_stop(LEDC_LOW_SPEED_MODE,LEDC_CHANNEL_0,0); return; }
    ledc_set_freq(LEDC_LOW_SPEED_MODE,LEDC_TIMER_0,frequency);
    ledc_set_duty(LEDC_LOW_SPEED_MODE,LEDC_CHANNEL_0,128);
    ledc_update_duty(LEDC_LOW_SPEED_MODE,LEDC_CHANNEL_0);
}
void buzzer_play(int frequency) { requested_tone=frequency; buzzer_tick(hardware_millis()); }
void buzzer_stop(void) { requested_tone=0; buzzer_tick(hardware_millis()); }
void buzzer_alert(void) { alert_started=hardware_millis(); alert_active=true; buzzer_tick(alert_started); }
void buzzer_alert_stop(void) { alert_active=false; buzzer_tick(hardware_millis()); }
#else
void buzzer_tick(uint32_t now) { (void)now; }
void buzzer_play(int frequency) { (void)frequency; }
void buzzer_stop(void) {}
void buzzer_alert(void) {}
void buzzer_alert_stop(void) {}
#endif
sensor_reading_t sensor_read(bool thermistor) {
    sensor_reading_t r={.celsius=NAN};
#if BOARD_HAS_SENSORS
    int raw_total=0,mv_total=0;
    for (int i=0;i<8;i++) {
        int raw=adc1_get_raw(thermistor ? THERMISTOR_CHANNEL : LIGHT_CHANNEL);
        if (raw<0) return r;
        int mv=(int)esp_adc_cal_raw_to_voltage(raw,&calibration);
        raw_total+=raw; mv_total+=mv;
    }
    r.raw=raw_total/8; r.volts=mv_total/8000.0f;
    r.level=(int)(r.volts*100/ADC_REFERENCE); if (r.level>100) r.level=100;
    if (thermistor && r.raw>8 && r.raw<4087 && r.volts>0 && r.volts<ADC_REFERENCE) {
        r.celsius=sensor_thermistor_c(r.volts,ADC_REFERENCE,THERMISTOR_SERIES,THERMISTOR_R25,
            THERMISTOR_BETA,THERMISTOR_TO_GROUND);
    }
#else
    (void)thermistor;
#endif
    return r;
}
void clock_update(bool online) {
    static bool started;
    if (online && !started) {
        esp_sntp_setoperatingmode(SNTP_OPMODE_POLL);
        esp_sntp_setservername(0,"ntp.aliyun.com");
        esp_sntp_setservername(1,"pool.ntp.org");
        esp_sntp_init(); started=true;
    }
}
bool clock_read(struct tm *out) {
    time_t now=time(NULL);
    if (now<1704067200) return false;
    return localtime_r(&now,out)!=NULL;
}
bool clock_text(char out[6]) {
    struct tm local;
    if (!clock_read(&local)) { out[0]=0; return false; }
    strftime(out,6,"%H:%M",&local); return true;
}
