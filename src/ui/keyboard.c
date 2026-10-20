#include "keyboard.h"
#include <string.h>

const char *keyboard_keys(const keyboard_t *k) {
    static const char *pages[]={
        "abcdefghijklmnopqrstuvwxyz0123456789-._/",
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._/",
        "!\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~0123456789"};
    return pages[k->page];
}
void keyboard_begin(keyboard_t *k, const char *initial, size_t limit) {
    memset(k,0,sizeof(*k)); k->limit=limit>128 ? 128 : limit;
    k->length=strlen(initial); if (k->length>k->limit) k->length=k->limit;
    memcpy(k->text,initial,k->length);
}
static void append(keyboard_t *k,char c) {
    if (k->length<k->limit) { k->text[k->length++]=c; k->text[k->length]=0; }
}
void keyboard_step(keyboard_t *k, bool forward) {
    int position = (k->row * 10 + k->column + (forward ? 1 : 44)) % 45;
    k->row = position / 10;
    k->column = position % 10;
}
edit_result_t keyboard_input(keyboard_t *k, shell_key_t key) {
    if (key==KEY_B) return CANCELLED;
    if (key==KEY_UP) k->row=(k->row+4)%5;
    if (key==KEY_DOWN) k->row=(k->row+1)%5;
    int cols=k->row==4 ? 5 : 10;
    if (k->column>=cols) k->column=cols-1;
    if (key==KEY_LEFT) k->column=(k->column+cols-1)%cols;
    if (key==KEY_RIGHT) k->column=(k->column+1)%cols;
    if (key!=KEY_A) return EDITING;
    if (k->row<4) append(k,keyboard_keys(k)[k->row*10+k->column]);
    else if (k->column==0) k->page=k->page==0 ? 1 : 0;
    else if (k->column==1) k->page=k->page==2 ? 0 : 2;
    else if (k->column==2) append(k,' ');
    else if (k->column==3 && k->length) k->text[--k->length]=0;
    else if (k->column==4) return ACCEPTED;
    return EDITING;
}
