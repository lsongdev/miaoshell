/* Run real sensor pages against tinymenu, with deterministic ADC readings. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "apps/registry.h"
#include "ui/shell.h"
#include "ui/appearance.h"
#include "ui/widgets.h"
#include "ui/theme.h"
#include "hal/hardware.h"

static uint32_t now;
static unsigned reads, revision=1, applied;
static bool requested_temperature;
static sensor_reading_t reading;
static tm_ui *context;
static bool error_menu;
static const char *output_dir;
uint32_t hardware_millis(void) { return now; }
sensor_reading_t sensor_read(bool thermistor) { requested_temperature=thermistor; reads++; return reading; }
unsigned appearance_revision(void) { return revision; }
void appearance_apply(tm_ui *ui) { applied++; ui->params.style.highlight=TM_HIGHLIGHT_FRAME; tm_ui_invalidate(ui); }
static void flush(const tm_fb *fb,int16_t first,int16_t end,void *user) { (void)fb; (void)first; (void)end; (void)user; }
void ui_context_init(tm_ui *ui,uint8_t *buffer,int height) {
    context=ui; tm_ui_init(ui,buffer,LCD_WIDTH,height,flush,NULL);
}
void ui_bitmap(const tm_fb *fb,int y) { assert(fb==&context->fb && y==0); error_menu=false; }
void ui_menu(int y,int height,int count,int selected,tm_option *options) {
    assert(y==UI_LIST_Y && height==LCD_HEIGHT && count==2 && selected==0);
    assert(strstr(options[0].text,"unavailable") && !strcmp(options[1].text,"Sensor out of range"));
    error_menu=true;
}
static tm_wave_data *wave(void) { return ((tm_wave_page*)context->current_page)->waves; }
static int latest(void) { tm_wave_data *w=wave(); return w->data[(w->idx_tail+w->depth-1)%w->depth]; }
static void draw(const app_t *app) { now+=10; app->draw(); }
static void settle(const app_t *app) { for(int i=0;i<80;i++) draw(app); }
static void snapshot(const char *name) {
    char path[512]; snprintf(path,sizeof(path),"%s/%s.ppm",output_dir,name);
    FILE *file=fopen(path,"wb"); assert(file);
    const tm_fb *fb=&context->fb;
    fprintf(file,"P6\n%d %d\n255\n",fb->w,fb->h);
    for (int y=0;y<fb->h;y++) for(int x=0;x<fb->w;x++) {
        bool on=fb->buf[(y/8)*fb->w+x] & (1u<<(y%8));
        unsigned char pixel[3]={on?230:16,on?240:20,on?255:28};
        fwrite(pixel,1,3,file);
    }
    fclose(file);
}
int main(int argc,char **argv) {
    assert(argc==2); output_dir=argv[1];
    now=1000; reading=(sensor_reading_t){.raw=2000,.volts=1.6f,.level=50,.celsius=25.2f};
    light_app.enter(); assert(!requested_temperature && reads==1 && latest()==50);
    now+=249; light_app.tick(now); assert(reads==1);
    now++; light_app.tick(now); assert(reads==2 && wave()->fixed_min==0 && wave()->fixed_max==100);
    settle(&light_app);
    for(int i=0;i<500;i++) {
        reading.level=50+(int)(35*sinf(i/13.0f)); now+=250; light_app.tick(now); draw(&light_app);
    }
    assert((wave()->idx_tail+wave()->depth-wave()->idx_head)%wave()->depth==319);
    snapshot("light-curve");
    light_app.input(KEY_A); draw(&light_app); assert(wave()->stopped);
    unsigned previous_reads=reads; uint16_t tail=wave()->idx_tail, shown=wave()->idx_show_tail;
    now+=2000; light_app.tick(now); assert(reads==previous_reads && wave()->idx_tail==tail);
    light_app.input(KEY_LEFT); draw(&light_app); assert(wave()->idx_show_tail!=shown);
    light_app.input(KEY_A); draw(&light_app); assert(!wave()->stopped);
    now+=250; light_app.tick(now); assert(reads==previous_reads+1);
    assert(!light_app.input(KEY_B));
    thermometer_app.enter(); assert(requested_temperature && latest()==252 && wave()->decimals==TM_DECIMALS_1);
    settle(&thermometer_app);
    for(int i=0;i<150;i++) {
        reading.celsius=23.0f+1.7f*sinf(i/17.0f); now+=250; thermometer_app.tick(now); draw(&thermometer_app);
    }
    assert(wave()->fixed_min==wave()->fixed_max); snapshot("temperature-curve");
    reading.celsius=-12.35f; now+=250; thermometer_app.tick(now); assert(latest()==-124);
    reading.celsius=NAN; now+=250; thermometer_app.tick(now); thermometer_app.draw(); assert(error_menu);
    assert(!thermometer_app.input(KEY_B));
    reading.celsius=INFINITY; now+=250; thermometer_app.tick(now); thermometer_app.draw(); assert(error_menu);
    reading.celsius=126; now+=250; thermometer_app.tick(now); thermometer_app.draw(); assert(error_menu);
    reading.celsius=20.1f; now+=250; thermometer_app.tick(now); settle(&thermometer_app);
    assert(!error_menu && latest()==201 && wave()->idx_head==0 && wave()->idx_tail==1);
    revision++; thermometer_app.draw(); assert(applied==1);
    /* Sensor apps share storage but restore their own sensor when resumed. */
    light_app.resume();
    assert(!requested_temperature && latest()==reading.level && wave()->decimals==TM_DECIMALS_0);
    thermometer_app.resume();
    assert(requested_temperature && latest()==201 && wave()->idx_tail==1);
    /* Sensor polling remains correct across the millisecond rollover. */
    now=UINT32_MAX-100; light_app.enter(); previous_reads=reads;
    now+=249; light_app.tick(now); assert(reads==previous_reads);
    now++; light_app.tick(now); assert(reads==previous_reads+1);
    puts("Sensor curve units, timing, history, pause, invalid readings and recovery tests passed");
}
