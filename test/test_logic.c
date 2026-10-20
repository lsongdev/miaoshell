#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "services/wifi_policy.h"
#include "ui/input.h"
#include "ui/keyboard.h"
#include "hal/sensor_math.h"
#include "apps/morse/morse.h"
#include "apps/timer/countdown.h"
#include "apps/stopwatch/stopwatch.h"
#include "apps/snake/snake.h"
#include "apps/2048/twenty48.h"
static void connect(wifi_policy_t *p, uint32_t now) {
    wifi_policy_join(p,now);
    assert(wifi_policy_actions(p)==NET_ACT_CONNECT);
    wifi_policy_associated(p,now+100);
    assert(p->state==NET_DHCP);
    wifi_policy_got_ip(p); assert(p->state==NET_ONLINE);
}
static void credentials(void) {
    wifi_credentials_t c={0},before;
    assert(!wifi_credentials_valid(&c));
    assert(wifi_credentials_set(&c,"open",""));
    assert(wifi_credentials_valid(&c)); before=c;
    assert(!wifi_credentials_set(&c,"","password"));
    assert(!wifi_credentials_set(&c,"secure","short"));
    assert(!memcmp(&before,&c,sizeof(c)));
    char ssid[34],password[65]; memset(ssid,'s',33); ssid[33]=0;
    memset(password,'p',64); password[64]=0;
    assert(!wifi_credentials_set(&c,ssid,"password"));
    ssid[32]=0; assert(!wifi_credentials_set(&c,ssid,password));
    password[63]=0; assert(wifi_credentials_set(&c,ssid,password));
    assert(wifi_credentials_valid(&c));
    memset(c.ssid,'s',sizeof(c.ssid)); assert(!wifi_credentials_valid(&c));
    c.ssid[32]=0; memset(c.password,'p',sizeof(c.password)); assert(!wifi_credentials_valid(&c));
}
static void scan_results(void) {
    wifi_network_t networks[WIFI_MAX_NETWORKS]={0}; size_t count=0;
    for (int i=0;i<50;i++) {
        wifi_network_t ap={.rssi=-100+i,.personal=true};
        snprintf(ap.ssid,sizeof(ap.ssid),"ap%d",i);
        wifi_network_add(networks,&count,&ap);
    }
    assert(count==WIFI_MAX_NETWORKS);
    for (size_t i=0;i<count;i++) assert(networks[i].rssi==-51-(int)i);
    wifi_network_t duplicate=networks[0]; duplicate.rssi=-90;
    wifi_network_add(networks,&count,&duplicate); assert(networks[0].rssi==-51);
    duplicate.rssi=-30; wifi_network_add(networks,&count,&duplicate);
    assert(count==24 && networks[0].rssi==-30);
    duplicate.secured=true; duplicate.rssi=-20; wifi_network_add(networks,&count,&duplicate);
    assert(count==24 && networks[0].secured && !networks[1].secured);
    duplicate.personal=false; duplicate.rssi=-10; wifi_network_add(networks,&count,&duplicate);
    assert(!networks[0].personal && networks[1].personal); // do not hide personal AP behind enterprise AP
    wifi_network_t hidden={.rssi=0}; wifi_network_add(networks,&count,&hidden);
    assert(count==24 && networks[0].rssi==-10);
    memset(hidden.ssid,'x',sizeof(hidden.ssid)); wifi_network_add(networks,&count,&hidden);
    assert(networks[0].rssi==-10);
    size_t unique=0;
    for (size_t i=0;i<count;i++) {
        if (i) assert(networks[i-1].rssi>=networks[i].rssi);
        for (size_t j=0;j<i;j++) assert(strcmp(networks[i].ssid,networks[j].ssid) ||
            networks[i].secured!=networks[j].secured || networks[i].personal!=networks[j].personal);
        unique++;
    }
    assert(unique==24);
}
static void scan_connection_race(void) {
    wifi_policy_t p={0}; wifi_policy_join(&p,0); wifi_policy_actions(&p);
    wifi_policy_scan(&p,100); assert(p.scan_requested && !p.scanning);
    assert(!wifi_policy_actions(&p)); assert(p.state==NET_CONNECTING);
    wifi_policy_associated(&p,200); wifi_policy_tick(&p,201);
    assert(!p.scanning && !wifi_policy_actions(&p));
    wifi_policy_got_ip(&p); wifi_policy_tick(&p,300);
    assert(p.state==NET_ONLINE && p.scanning);
    assert(wifi_policy_actions(&p)==NET_ACT_SCAN);
    wifi_policy_scan(&p,301); assert(!p.scan_requested && !wifi_policy_actions(&p));
    wifi_policy_scan_done(&p,true,400); assert(!p.scanning && !p.scan_failed);
    assert(p.state==NET_ONLINE);
    wifi_policy_scan(&p,500); wifi_policy_actions(&p);
    wifi_policy_disconnected(&p,NET_ERROR_LINK,600,0);
    assert(p.state==NET_BACKOFF && p.scanning);
    assert(!wifi_policy_actions(&p));
    wifi_policy_tick(&p,2000); assert(!wifi_policy_actions(&p)); // retry blocked during scan
    wifi_policy_scan_done(&p,true,2100);
    assert(p.state==NET_CONNECTING && wifi_policy_actions(&p)==NET_ACT_CONNECT);
}
static void pause_and_switch(void) {
    wifi_policy_t p={0}; connect(&p,0);
    wifi_policy_pause(&p,200); assert(!p.enabled && p.state==NET_STOPPING);
    assert(wifi_policy_actions(&p)==NET_ACT_DISCONNECT);
    wifi_policy_got_ip(&p); assert(p.state==NET_STOPPING); // stale IP ignored
    wifi_policy_disconnected(&p,NET_ERROR_LINK,300,0); assert(p.state==NET_IDLE);
    wifi_policy_tick(&p,100000); assert(!wifi_policy_actions(&p));
    connect(&p,100000);
    wifi_policy_join(&p,100300); assert(p.state==NET_STOPPING);
    assert(wifi_policy_actions(&p)==NET_ACT_DISCONNECT);
    wifi_policy_join(&p,100301); assert(!wifi_policy_actions(&p)); // coalesced switch
    wifi_policy_disconnected(&p,NET_ERROR_NONE,100400,0);
    assert(p.state==NET_CONNECTING && wifi_policy_actions(&p)==NET_ACT_CONNECT);
    wifi_policy_pause(&p,100500); wifi_policy_actions(&p);
    wifi_policy_tick(&p,102500); assert(p.state==NET_RECOVERING);
    assert(wifi_policy_actions(&p)==NET_ACT_RESTART);
    wifi_policy_started(&p,102600); assert(p.state==NET_IDLE && !p.enabled);
}
static void retry_and_auth(void) {
    wifi_policy_t p={0}; uint32_t now=0;
    wifi_policy_join(&p,now); wifi_policy_actions(&p);
    for (int i=0;i<3;i++) {
        wifi_policy_disconnected(&p,NET_ERROR_AUTH,now,0);
        if (i==2) { assert(p.state==NET_FAILED); break; }
        assert(p.state==NET_BACKOFF && p.retry_ms==(1000u<<i));
        uint32_t deadline=p.deadline;
        wifi_policy_disconnected(&p,NET_ERROR_AUTH,now+1,0);
        assert(p.deadline==deadline && p.failures==i+1);
        wifi_policy_tick(&p,deadline-1); assert(!wifi_policy_actions(&p));
        now=deadline; wifi_policy_tick(&p,now);
        assert(wifi_policy_actions(&p)==NET_ACT_CONNECT);
    }
    wifi_policy_tick(&p,1000000); assert(!wifi_policy_actions(&p));
    wifi_policy_join(&p,1000001); assert(p.failures==0 && p.state==NET_CONNECTING);
    wifi_policy_actions(&p);
    for (int i=0;i<12;i++) {
        wifi_policy_disconnected(&p,NET_ERROR_NO_AP,now,500);
        assert(p.state==NET_BACKOFF && p.retry_ms<=30000 && p.retry_ms>=1000);
        now=p.deadline; wifi_policy_tick(&p,now); assert(wifi_policy_actions(&p)==NET_ACT_CONNECT);
    }
    wifi_policy_associated(&p,now+1); wifi_policy_got_ip(&p);
    assert(p.failures==0 && p.error==NET_ERROR_NONE);
}
static void timeouts_and_rollover(void) {
    wifi_policy_t p={0}; uint32_t now=UINT32_MAX-500;
    wifi_policy_join(&p,now); wifi_policy_actions(&p);
    wifi_policy_tick(&p,now+14999); assert(p.state==NET_CONNECTING);
    wifi_policy_tick(&p,now+15000); assert(p.state==NET_STOPPING && p.error==NET_ERROR_CONNECT_TIMEOUT);
    assert(wifi_policy_actions(&p)==NET_ACT_DISCONNECT);
    wifi_policy_disconnected(&p,NET_ERROR_LINK,now+15001,0); assert(p.state==NET_BACKOFF);
    wifi_policy_tick(&p,p.deadline); assert(wifi_policy_actions(&p)==NET_ACT_CONNECT);
    now=p.deadline+100; wifi_policy_associated(&p,now);
    wifi_policy_tick(&p,now+15000); assert(p.error==NET_ERROR_DHCP);
    wifi_policy_actions(&p); wifi_policy_disconnected(&p,NET_ERROR_LINK,now+15001,0);
    assert(p.state==NET_BACKOFF && p.error==NET_ERROR_DHCP);
    wifi_policy_scan(&p,now+15002); assert(p.scanning); wifi_policy_actions(&p);
    wifi_policy_tick(&p,now+27002);
    assert(p.state==NET_RECOVERING && p.scan_failed && !p.scanning);
    assert(wifi_policy_actions(&p)==(NET_ACT_CANCEL_SCAN|NET_ACT_RESTART));
    wifi_policy_scan_done(&p,true,now+27003); assert(p.state==NET_RECOVERING);
    wifi_policy_scan(&p,now+27004); assert(p.scan_requested && !p.scanning);
    wifi_policy_started(&p,now+27005); assert(p.scanning && p.state==NET_BACKOFF);
    assert(wifi_policy_actions(&p)==NET_ACT_SCAN);
}
static void switch_during_scan(void) {
    wifi_policy_t p={0}; connect(&p,0);
    wifi_policy_scan(&p,100); assert(wifi_policy_actions(&p)==NET_ACT_SCAN);
    wifi_policy_join(&p,200); assert(p.state==NET_STOPPING && p.scanning);
    assert(!wifi_policy_actions(&p));
    wifi_policy_disconnected(&p,NET_ERROR_LINK,201,0);
    assert(p.state==NET_STOPPING && !wifi_policy_actions(&p));
    wifi_policy_scan_done(&p,true,300);
    assert(p.state==NET_STOPPING && wifi_policy_actions(&p)==NET_ACT_DISCONNECT);
    wifi_policy_disconnected(&p,NET_ERROR_NONE,301,0);
    assert(!p.scanning && wifi_policy_actions(&p)==NET_ACT_CONNECT);
    wifi_policy_associated(&p,400); wifi_policy_got_ip(&p);
    wifi_policy_scan(&p,500); wifi_policy_actions(&p);
    wifi_policy_pause(&p,600); assert(!p.enabled && !wifi_policy_actions(&p));
    wifi_policy_scan_done(&p,false,700); assert(wifi_policy_actions(&p)==NET_ACT_DISCONNECT);
    wifi_policy_disconnected(&p,NET_ERROR_NONE,701,0);
    assert(p.state==NET_IDLE && !wifi_policy_actions(&p));
}
static void auth_budget_is_consecutive(void) {
    wifi_policy_t p={0}; wifi_policy_join(&p,0); wifi_policy_actions(&p);
    uint32_t now=0;
    for (int i=0;i<6;i++) {
        wifi_policy_disconnected(&p,NET_ERROR_NO_AP,now,0);
        now=p.deadline; wifi_policy_tick(&p,now); wifi_policy_actions(&p);
    }
    wifi_policy_disconnected(&p,NET_ERROR_AUTH,now,0);
    assert(p.state==NET_BACKOFF && p.auth_failures==1);
    now=p.deadline; wifi_policy_tick(&p,now); wifi_policy_actions(&p);
    wifi_policy_disconnected(&p,NET_ERROR_LINK,now,0); assert(p.auth_failures==0);
}
static void randomized_interleavings(void) {
    uint32_t rng=1234567,now=UINT32_MAX-10000;
    wifi_policy_t p={0};
    for (int i=0;i<100000;i++) {
        rng=rng*1664525u+1013904223u; now+=rng%200;
        switch ((rng>>16)%11) {
        case 0: wifi_policy_join(&p,now); break;
        case 1: wifi_policy_pause(&p,now); break;
        case 2: wifi_policy_scan(&p,now); break;
        case 3: wifi_policy_scan_done(&p,true,now); break;
        case 4: wifi_policy_associated(&p,now); break;
        case 5: wifi_policy_got_ip(&p); break;
        case 6: wifi_policy_disconnected(&p,NET_ERROR_LINK,now,rng); break;
        case 7: wifi_policy_disconnected(&p,NET_ERROR_AUTH,now,rng); break;
        case 8: wifi_policy_driver_failed(&p,now); break;
        case 9: wifi_policy_started(&p,now); break;
        default: break;
        }
        wifi_policy_tick(&p,now);
        unsigned a=wifi_policy_actions(&p);
        assert(!((a&NET_ACT_CONNECT) && (a&NET_ACT_SCAN)));
        if (a&NET_ACT_CONNECT) assert(p.enabled && !p.scanning && p.state==NET_CONNECTING);
        if (a&NET_ACT_SCAN) assert(p.scanning && p.state!=NET_CONNECTING && p.state!=NET_DHCP);
        assert(p.failures<=6);
        if (!p.enabled) assert(p.state!=NET_ONLINE && p.state!=NET_CONNECTING && p.state!=NET_DHCP);
    }
}
static void sensor_math(void) {
    const uint8_t n[]={0x80,0},p[]={0x7f,0xff};
    assert(sensor_signed_word(n)==-32768 && sensor_signed_word(p)==32767);
    assert(fabsf(sensor_thermistor_c(1.65f,3.3f,10000,10000,3950,true)-25)<0.01f);
    assert(sensor_thermistor_c(1,3.3f,10000,10000,3950,true)>25);
    assert(sensor_thermistor_c(1,3.3f,10000,10000,3950,false)<25);
    assert(isnan(sensor_thermistor_c(0,3.3f,10000,10000,3950,true)));
    assert(isnan(sensor_thermistor_c(3.3f,3.3f,10000,10000,3950,true)));
    assert(fabsf(sensor_heading(0,-1)-270)<0.01f);
    assert(isnan(sensor_heading(0,0)) && isnan(sensor_heading(NAN,1)));
    assert(sensor_heading(1,-1e-9f)<360);
}
static struct { shell_key_t key; bool hold; int count; } received;
static void input_event(shell_key_t key, bool hold, void *user) {
    (void)user;
    received.key=key; received.hold=hold; received.count++;
}
static void input_buttons(void) {
    input_t input; input_init(&input);
    bool pressed[KEY_NONE]={0};
    uint32_t now=UINT32_MAX-100;
#define SAMPLE(t) input_update(&input,pressed,now+(uint32_t)(t),input_event,NULL)
    SAMPLE(0);
    pressed[KEY_A]=true; SAMPLE(1); SAMPLE(15);
    assert(received.count==0);
    pressed[KEY_A]=false; SAMPLE(16);
    pressed[KEY_A]=true; SAMPLE(17); SAMPLE(32);
    assert(received.count==1 && received.key==KEY_A && !received.hold);
    assert(input_pressed(&input,KEY_A));
    pressed[KEY_A]=false; SAMPLE(33); SAMPLE(48);
    assert(received.count==1 && !input_pressed(&input,KEY_A));
    pressed[KEY_B]=true; SAMPLE(50); SAMPLE(65);
    assert(received.count==1);
    pressed[KEY_B]=false; SAMPLE(80); SAMPLE(95);
    assert(received.count==2 && received.key==KEY_B && !received.hold);
    pressed[KEY_B]=true; SAMPLE(100); SAMPLE(115); SAMPLE(914);
    assert(received.count==2);
    SAMPLE(915);
    assert(received.count==3 && received.key==KEY_B && received.hold);
    pressed[KEY_A]=true; SAMPLE(920); SAMPLE(935);
    assert(received.count==3);
    pressed[KEY_B]=false; SAMPLE(940); SAMPLE(955);
    assert(received.count==3);
    input_init(&input); received.count=0;
    SAMPLE(1000);
    assert(input_pressed(&input,KEY_A) && received.count==0);
    /* Same repeat timing as examples/xiaomiao; A never repeats. */
    pressed[KEY_DOWN]=true; SAMPLE(1010); SAMPLE(1025);
    assert(received.count==1 && received.key==KEY_DOWN);
    SAMPLE(1424); assert(received.count==1);
    SAMPLE(1425); assert(received.count==2 && !received.hold);
    SAMPLE(1534); assert(received.count==2);
    SAMPLE(1535); assert(received.count==3);
#undef SAMPLE
}
static void morse_table(void) {
    const char *all="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.,?'!/()&:;=+-_\"$@";
    for (const char *c=all;*c;c++) {
        const char *code=morse_encode(*c);
        assert(code && strlen(code)<=MORSE_MAX_SYMBOLS && morse_decode(code)==*c);
    }
    assert(!strcmp(morse_encode('s'),"...") && !morse_encode(' ') && !morse_encode('#'));
    assert(!morse_decode("") && !morse_decode("........"));
    assert(morse_unit_ms(20)==60 && morse_unit_ms(0)==1200);
    assert(morse_duration_units("PARIS ")==50);   /* the standard word */
}
static void morse_keyer(void) {
    morse_keyer_t k; morse_keyer_init(&k,100); uint32_t t=1000;
    assert(!morse_keyer_update(&k,false,t));
    morse_keyer_update(&k,true,t); morse_keyer_update(&k,false,t+=90);     /* dot */
    assert(!morse_keyer_update(&k,false,t+=100));
    morse_keyer_update(&k,true,t); morse_keyer_update(&k,false,t+=250);    /* dash */
    assert(!strcmp(k.code,".-"));
    assert(!morse_keyer_update(&k,false,t+299));
    assert(morse_keyer_update(&k,false,t+300)=='A' && k.length==0);
    assert(!morse_keyer_update(&k,false,t+699));
    assert(morse_keyer_update(&k,false,t+700)==' ');
    assert(!morse_keyer_update(&k,false,t+5000));                         /* one space only */
    t+=6000;
    for (int i=0;i<8;i++) { morse_keyer_update(&k,true,t); morse_keyer_update(&k,false,t+=50); t+=50; }
    assert(morse_keyer_update(&k,false,t+300)=='?');                      /* too long */
    t=UINT32_MAX-50; morse_keyer_update(&k,true,t); morse_keyer_update(&k,false,t+=300);
    assert(morse_keyer_update(&k,false,t+300)=='T');                      /* timer wraps */
}
static void morse_player(void) {
    const char *texts[]={"SOS","E E","a#b",""," "};
    for (size_t n=0;n<sizeof(texts)/sizeof(texts[0]);n++) {
        morse_player_t p; uint32_t start=UINT32_MAX-3000,t=start,on=0,tones=0; bool was=false;
        morse_player_start(&p,texts[n],10,t);
        while (morse_player_update(&p,t)) {
            if (p.tone) on++;
            if (p.tone && !was) tones++;
            was=p.tone; t++;
            assert(t-start<100000);
        }
        assert(t-start==morse_duration_units(texts[n])*10);
        if (n==0) assert(tones==9 && on==(3+9+3)*10);
        if (n==2) assert(tones==6);   /* '#' is skipped */
        assert(!p.tone);
    }
    morse_player_t p; morse_player_start(&p,"T",10,0); morse_player_update(&p,0);
    assert(p.tone); morse_player_stop(&p); assert(!p.running && !p.tone && !morse_player_update(&p,100));
}
static int next_rand_dir(uint32_t x) { x^=x<<13; x^=x>>17; x^=x<<5; return (int)(x%4); }
static void snake_rules(void) {
    snake_t s; snake_init(&s,42);
    uint16_t head=snake_segment(&s,0);
    assert(s.length==3 && s.alive && !s.occupied[s.food]);
    snake_turn(&s,SNAKE_LEFT); assert(s.next_dir==SNAKE_RIGHT);        /* no reversal */
    s.food=head+2;                                                      /* force food ahead */
    assert(snake_step(&s)==SNAKE_MOVED && snake_segment(&s,0)==head+1 && s.length==3);
    assert(snake_step(&s)==SNAKE_ATE && s.length==4 && s.score==1 && !s.occupied[s.food]);
    snake_turn(&s,SNAKE_UP); snake_turn(&s,SNAKE_DOWN);                 /* only the last queued turn counts */
    assert(s.next_dir==SNAKE_DOWN);
    while (snake_step(&s)!=SNAKE_DIED) assert(s.alive);                 /* runs into the bottom wall */
    assert(!s.alive && snake_step(&s)==SNAKE_DIED);
    /* Turning back into the body kills; following the tail does not. */
    snake_init(&s,1); s.food=0;
    for (int i=0;i<3;i++) { s.food=snake_segment(&s,0)+1; snake_step(&s); }   /* length 6 */
    s.food=0; snake_turn(&s,SNAKE_UP); snake_step(&s); snake_turn(&s,SNAKE_LEFT); snake_step(&s);
    snake_turn(&s,SNAKE_DOWN); assert(snake_step(&s)==SNAKE_DIED);
    snake_init(&s,1); s.food=0;
    s.food=snake_segment(&s,0)+1; snake_step(&s);                        /* length 4: a 2x2 loop */
    s.food=0; snake_turn(&s,SNAKE_UP); assert(snake_step(&s)==SNAKE_MOVED);
    snake_turn(&s,SNAKE_LEFT); assert(snake_step(&s)==SNAKE_MOVED);
    snake_turn(&s,SNAKE_DOWN); assert(snake_step(&s)==SNAKE_MOVED);    /* enters the cell the tail leaves */
    uint32_t total=0; for (uint16_t c=0;c<SNAKE_CELLS;c++) total+=s.occupied[c];
    assert(total==s.length);
    s.score=0; assert(snake_interval_ms(&s)==160); s.score=100; assert(snake_interval_ms(&s)==70);
}
static void t48_line(const uint8_t in[4], t48_dir_t dir, const uint8_t out[4], uint32_t score) {
    t48_t g={0}; memcpy(g.tiles[0],in,4); g.rng=7;
    if (dir==T48_LEFT) { t48_move(&g,dir); assert(g.score==score); for (int i=0;i<4;i++) if (out[i]) assert(g.tiles[0][i]==out[i]); }
}
static void t48_rules(void) {
    const uint8_t a[]={1,1,1,1},a2[]={2,2,0,0}; t48_line(a,T48_LEFT,a2,8);
    const uint8_t b[]={1,1,2,0},b2[]={2,2,0,0}; t48_line(b,T48_LEFT,b2,4);   /* merged tile does not merge again */
    const uint8_t c[]={0,2,0,2},c2[]={3,0,0,0}; t48_line(c,T48_LEFT,c2,8);
    t48_t g; t48_init(&g,99); int tiles=0;
    for (int r=0;r<4;r++) for (int col=0;col<4;col++) tiles+=g.tiles[r][col]!=0;
    assert(tiles==2 && t48_can_move(&g));
    memset(&g,0,sizeof g); g.tiles[0][0]=1; assert(!t48_move(&g,T48_LEFT) && !t48_move(&g,T48_UP));
    assert(t48_move(&g,T48_RIGHT) && g.tiles[0][3]==1);
    int e=1; for (int r=0;r<4;r++) for (int col=0;col<4;col++) g.tiles[r][col]=(uint8_t)(e++ % 15 + 1);
    assert(!t48_can_move(&g));
    memset(&g,0,sizeof g); g.tiles[3][0]=10; g.tiles[3][1]=10; t48_move(&g,T48_LEFT);
    assert(g.won && g.tiles[3][0]==11 && t48_value(11)==2048);
    memset(&g,0,sizeof g); g.tiles[0][2]=1; g.tiles[3][2]=1; t48_move(&g,T48_DOWN); assert(g.tiles[3][2]==2);
    for (uint32_t seed=1;seed<200;seed++) {   /* random play never corrupts the board */
        t48_init(&g,seed);
        for (int i=0;i<2000 && t48_can_move(&g);i++) t48_move(&g,(t48_dir_t)(next_rand_dir(seed+i)));
        for (int r=0;r<4;r++) for (int col=0;col<4;col++) assert(g.tiles[r][col]<=17);
    }
}
static void countdown_rules(void) {
    countdown_t t; countdown_init(&t);
    assert(t.state==COUNTDOWN_READY && t.remaining_ms==300000);
    assert(!countdown_set(&t,0) && !countdown_set(&t,COUNTDOWN_MAX_SECONDS+1));
    assert(countdown_set(&t,10));
    countdown_start(&t,100);
    assert(!countdown_set(&t,20));
    assert(!countdown_tick(&t,1100) && t.remaining_ms==9000);
    countdown_start(&t,2100); /* Repeated start must not postpone the countdown. */
    assert(!countdown_pause(&t,2600));
    assert(t.state==COUNTDOWN_PAUSED && t.remaining_ms==7500);
    assert(!countdown_tick(&t,1000000) && t.remaining_ms==7500);
    assert(!countdown_set(&t,1));
    countdown_start(&t,1000000);
    assert(!countdown_tick(&t,1007499) && t.remaining_ms==1);
    assert(countdown_tick(&t,1007500) && t.state==COUNTDOWN_FINISHED);
    assert(!countdown_tick(&t,1007501));
    countdown_start(&t,2000000);
    assert(t.remaining_ms==10000 && t.state==COUNTDOWN_RUNNING);
    countdown_reset(&t); assert(t.remaining_ms==10000 && t.state==COUNTDOWN_READY);
    assert(countdown_set(&t,COUNTDOWN_MAX_SECONDS));
    countdown_start(&t,UINT32_MAX-100);
    assert(!countdown_tick(&t,899) && t.remaining_ms==COUNTDOWN_MAX_SECONDS*1000-1000);
    assert(countdown_tick(&t,COUNTDOWN_MAX_SECONDS*1000+899)); /* Delayed loop, across wrap. */
    countdown_reset(&t); assert(countdown_set(&t,1));
    countdown_start(&t,0); assert(countdown_pause(&t,1001));
    assert(t.state==COUNTDOWN_FINISHED && !countdown_tick(&t,1002));
}
static void stopwatch_rules(void) {
    stopwatch_t w; stopwatch_init(&w);
    assert(w.state==STOPWATCH_READY && w.elapsed_ms==0);
    stopwatch_tick(&w,9999); assert(w.elapsed_ms==0);
    stopwatch_start(&w,100);
    stopwatch_tick(&w,1100); assert(w.elapsed_ms==1000);
    stopwatch_start(&w,1200); /* Repeated start preserves the last tick. */
    stopwatch_pause(&w,1355);
    assert(w.state==STOPWATCH_PAUSED && w.elapsed_ms==1255);
    stopwatch_pause(&w,8000); stopwatch_tick(&w,9000); assert(w.elapsed_ms==1255);
    stopwatch_start(&w,9000); stopwatch_tick(&w,9745); assert(w.elapsed_ms==2000);
    stopwatch_pause(&w,9754); assert(w.elapsed_ms==2009);
    stopwatch_reset(&w); assert(w.state==STOPWATCH_READY && w.elapsed_ms==0);
    stopwatch_start(&w,UINT32_MAX-50); stopwatch_tick(&w,49);
    assert(w.elapsed_ms==100 && w.state==STOPWATCH_RUNNING);
    w.elapsed_ms=STOPWATCH_MAX_MS-5;
    stopwatch_tick(&w,59);
    assert(w.elapsed_ms==STOPWATCH_MAX_MS && w.state==STOPWATCH_LIMIT);
    stopwatch_start(&w,1000); stopwatch_tick(&w,2000);
    assert(w.elapsed_ms==STOPWATCH_MAX_MS && w.state==STOPWATCH_LIMIT);
    stopwatch_reset(&w); stopwatch_start(&w,3000); stopwatch_tick(&w,3010);
    assert(w.elapsed_ms==10 && w.state==STOPWATCH_RUNNING);
    stopwatch_reset(&w); stopwatch_tick(&w,4000); assert(w.elapsed_ms==0);
}
static void keyboard_rules(void) {
    keyboard_t k; keyboard_begin(&k,"",3);
    keyboard_input(&k,KEY_A); keyboard_input(&k,KEY_RIGHT); keyboard_input(&k,KEY_A);
    keyboard_input(&k,KEY_RIGHT); keyboard_input(&k,KEY_A); keyboard_input(&k,KEY_A);
    assert(!strcmp(k.text,"abc"));
    keyboard_input(&k,KEY_UP); /* wrap to bottom controls, column 2 (space) */
    keyboard_input(&k,KEY_RIGHT); keyboard_input(&k,KEY_A);
    assert(!strcmp(k.text,"ab"));
    keyboard_input(&k,KEY_RIGHT); assert(keyboard_input(&k,KEY_A)==ACCEPTED);
    assert(keyboard_input(&k,KEY_B)==CANCELLED);
    keyboard_begin(&k,"abcdef",2); assert(!strcmp(k.text,"ab"));
    keyboard_begin(&k,"",128); keyboard_input(&k,KEY_UP);
    assert(k.row==4); keyboard_input(&k,KEY_LEFT); assert(k.column==4);
    keyboard_input(&k,KEY_RIGHT); assert(k.column==0);
    keyboard_input(&k,KEY_A); assert(k.page==1);
    keyboard_input(&k,KEY_A); assert(k.page==0);
    keyboard_input(&k,KEY_RIGHT); keyboard_input(&k,KEY_A); assert(k.page==2);
    keyboard_input(&k,KEY_A); assert(k.page==0);
    char all[95]={0};
    for (int page=0;page<3;page++) {
        k.page=page;
        for (int i=0;i<40;i++) all[(unsigned char)keyboard_keys(&k)[i]-32]=1;
    }
    for (int c=33;c<=126;c++) assert(all[c-32]);
    keyboard_begin(&k,"",128); keyboard_input(&k,KEY_UP);
    keyboard_input(&k,KEY_RIGHT); keyboard_input(&k,KEY_RIGHT);
    keyboard_input(&k,KEY_A); assert(!strcmp(k.text," "));
    keyboard_begin(&k, "", 128);
    for (int i = 0; i < 45; i++) {
        assert(k.row * 10 + k.column == i);
        keyboard_step(&k, true);
    }
    assert(k.row == 0 && k.column == 0);
    keyboard_step(&k, false);
    assert(k.row == 4 && k.column == 4);
    assert(keyboard_input(&k, KEY_A) == ACCEPTED);
}
int main(void) {
    credentials(); scan_results(); scan_connection_race(); pause_and_switch(); retry_and_auth();
    timeouts_and_rollover(); switch_during_scan(); auth_budget_is_consecutive();
    randomized_interleavings(); sensor_math(); input_buttons();
    morse_table(); morse_keyer(); morse_player(); snake_rules(); t48_rules();
    countdown_rules();
    stopwatch_rules(); keyboard_rules();
    puts("C Wi-Fi policy, credential, button, navigation, Morse and game tests passed");
}
