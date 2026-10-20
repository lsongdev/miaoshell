/* Use the real shell and compositor with controllable host services. */
#include "host/ui_fixture.h"

static char lifecycle[64];
static size_t lifecycle_size;
static unsigned parent_inputs, child_inputs;
static void record(char event) {
    assert(lifecycle_size + 1 < sizeof(lifecycle));
    lifecycle[lifecycle_size++] = event;
    lifecycle[lifecycle_size] = 0;
}
static void parent_enter(void) { record('E'); }
static void parent_suspend(void) { record('S'); }
static void parent_resume(void) { record('R'); }
static void parent_leave(void) { record('L'); }
static void child_enter(void) { record('e'); }
static void child_leave(void) { record('l'); }
static bool child_input(shell_key_t key) { (void)key; child_inputs++; return true; }
static const app_t child = {
    .title = "Child", .enter = child_enter, .leave = child_leave,
    .input = child_input, .draw = empty,
};
static bool parent_input(shell_key_t key) {
    parent_inputs++;
    if (key == KEY_A || key == KEY_B) assert(shell_open_app(&child));
    /* An app may navigate and decline the original B event. */
    return false;
}
static const app_t parent = {
    .title = "Parent", .enter = parent_enter, .suspend = parent_suspend,
    .resume = parent_resume, .leave = parent_leave, .input = parent_input, .draw = empty,
};
static bool open_editor(shell_key_t key) {
    if (key == KEY_B) shell_edit("Opened by B", "", 3, done);
    return false;
}
static const app_t editor_parent = {.title = "Editor parent", .input = open_editor, .draw = empty};

int main(int argc, char **argv) {
    assert(argc == 2); output_dir = argv[1];
    /* Failed panel initialization must allow a clean retry; success is idempotent. */
    panel_error = 1;
    assert(display_init() == 1 && panel_inits == 1);
    panel_error = ESP_OK;
    assert(display_init() == ESP_OK && panel_inits == 2);
    assert(display_init() == ESP_OK && panel_inits == 2);
    display_clear(0);
    display_text_fit(0, 0, 1, COLOR_TEXT, 1, "Too wide");
    display_flush();
    for (size_t i = 0; i < sizeof(panel) / sizeof(panel[0]); i++) assert(panel[i] == 0);
    display_text_fit(0, 0, 5, COLOR_TEXT, 1, "Too wide");
    display_flush();
    unsigned lit = 0;
    for (int y = 0; y < LCD_HEIGHT; y++) for (int x = 0; x < LCD_WIDTH; x++) {
        if (panel[y * LCD_WIDTH + x]) { assert(x < 5 && y < 8); lit++; }
    }
    assert(lit > 0);
    shell_init();

    assert(!shell_open_app(NULL));
    const app_t invalid = {.title = "Missing draw"};
    assert(!shell_open_app(&invalid));
    assert(shell_open_app(&parent));
    settle();
    /* Ordinary apps own every pixel: no title/time/RSSI chrome remains. */
    for (size_t i = 0; i < sizeof(panel) / sizeof(panel[0]); i++)
        assert(panel[i] == __builtin_bswap16(COLOR_BG));
    assert(!shell_open_app(&parent));
    assert(shell_open_app(&child));
    assert(!shell_open_app(&parent));
    assert(!strcmp(lifecycle, "ESe"));
    shell_edit("Draft", "", 3, done);
    shell_close_app();
    assert(!strcmp(lifecycle, "ESelR"));
    key(KEY_A, false);
    assert(parent_inputs == 1 && committed == 0); /* Editor was cancelled on close. */
    shell_home();
    assert(!strcmp(lifecycle, "ESelRSelL")); /* No resume while unwinding home. */

    assert(shell_open_app(&parent));
    pending = KEY_A; pending_extra = KEY_A; pending_long = false;
    frame();
    assert(parent_inputs == 2 && child_inputs == 0); /* No input leaks into child. */
    shell_close_app();
    key(KEY_B, false);
    assert(parent_inputs == 3 && child_inputs == 0); /* B did not close the new child. */
    shell_home();

    assert(shell_open_app(&editor_parent));
    key(KEY_B, false); key(KEY_A, false); key(KEY_A, false);
    key(KEY_UP, false); key(KEY_LEFT, false); key(KEY_A, false);
    assert(committed == 1 && !strcmp(result, "a")); /* B did not dismiss the new editor. */
    shell_home(); committed = 0;

    app_t stack[6];
    for (size_t i = 0; i < 6; i++) stack[i] = (app_t){.title = "Stack", .draw = empty};
    for (size_t i = 0; i < 5; i++) assert(shell_open_app(&stack[i]));
    shell_edit("Keep editor on rejected navigation", "", 3, done);
    assert(!shell_open_app(&stack[5]));
    key(KEY_A, false); key(KEY_A, false);
    key(KEY_UP, false); key(KEY_LEFT, false); key(KEY_A, false);
    assert(committed == 1 && !strcmp(result, "a"));
    shell_home();

    /* Standalone editors also support the global home gesture. */
    shell_edit("Standalone", "", 3, done);
    key(KEY_B, true); key(KEY_A, false);
    assert(committed == 1);
    shell_home();
    puts("Navigation lifecycle, editor ownership, input isolation and display recovery passed");
    return 0;
}
