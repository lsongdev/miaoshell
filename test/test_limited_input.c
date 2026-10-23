#include <assert.h>
#include <stdio.h>
#include "boards/board.h"
#include "ui/limited_input.h"
static unsigned count;
static shell_key_t last;
static bool home;
static void event(shell_key_t key, bool held, void *user) {
    (void)user; count++; last=key; home=held;
}
static limited_input_t state;
static uint32_t now;
static void sample(bool prev,bool next,bool ok,uint32_t elapsed) {
    bool pressed[3]={prev,next,ok}; now+=elapsed;
    limited_input_update(&state,pressed,now,event,NULL);
}
int main(void) {
    limited_input_init(&state, BOARD_TWO_BUTTONS);
    sample(false,false,false,1);
    sample(false,true,false,1); sample(false,true,false,25);
    assert(count==0);
    assert(limited_input_pressed(&state, KEY_DOWN));
    assert(limited_input_pressed(&state, KEY_UP) == (bool)BOARD_TWO_BUTTONS);
    assert(!limited_input_pressed(&state, KEY_LEFT));
    assert(limited_input_pressed(&state, KEY_RIGHT) == !BOARD_TWO_BUTTONS);
    assert(!limited_input_pressed(&state, KEY_NONE));
    sample(false,false,false,20); sample(false,false,false,25);
    assert(count==1 && last==KEY_DOWN && !home);
    assert(!limited_input_pressed(&state, KEY_DOWN));
    assert(!limited_input_pressed(&state, KEY_UP));
    sample(false,true,false,1); sample(false,true,false,25);
    sample(false,true,false,400);
    assert(count==2 && last==(BOARD_TWO_BUTTONS ? KEY_UP : KEY_RIGHT));
    sample(false,true,false,110); assert(count==3);
    sample(false,false,false,1); sample(false,false,false,25); assert(count==3);
    sample(false,false,true,1); sample(false,false,true,25);
    sample(false,false,false,40); sample(false,false,false,25);
    assert(count==4 && last==KEY_A);
    sample(false,false,true,1); sample(false,false,true,25);
    sample(false,false,true,450); assert(count==5 && last==KEY_B && !home);
    sample(false,false,true,800); assert(count==6 && last==KEY_B && home);
    sample(false,false,true,800); assert(count==6);
    sample(false,false,false,1); sample(false,false,false,25); assert(count==6);
    // Rollover must preserve long-press timing.
    limited_input_init(&state, BOARD_TWO_BUTTONS); now=UINT32_MAX-100;
    sample(false,false,false,1);
    sample(false,false,true,1); sample(false,false,true,25);
    sample(false,false,true,450); assert(count==7 && last==KEY_B && !home);
#if !BOARD_TWO_BUTTONS
    limited_input_init(&state, false); now=0; count=0;
    sample(false,false,false,1);
    sample(true,false,false,1); sample(true,false,false,25);
    assert(limited_input_pressed(&state, KEY_UP) && limited_input_pressed(&state, KEY_LEFT));
    assert(!limited_input_pressed(&state, KEY_DOWN));
    sample(false,false,false,1); sample(false,false,false,25);
    assert(count==1 && last==KEY_UP);
    sample(true,false,false,1); sample(true,false,false,25);
    sample(true,false,false,400); assert(count==2 && last==KEY_LEFT);
    sample(true,false,false,110); assert(count==3 && last==KEY_LEFT);
    sample(false,false,false,1); sample(false,false,false,25); assert(count==3);
#endif
    puts("Limited-button clicks, holds, repeat, home and rollover passed");
}
