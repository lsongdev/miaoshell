#pragma once
#include <stdbool.h>
#include <stddef.h>

#define FILE_PATH_MAX 512
#define FILE_NAME_MAX 255
#define FILE_PAGE_SIZE 8

typedef struct {
    char name[FILE_NAME_MAX + 1];
    bool directory;
} file_entry_t;

typedef struct {
    /* Relative to the root; empty means root. No trailing slash. */
    char directory[FILE_PATH_MAX];
    size_t offset, count;
    bool more;
    file_entry_t entries[FILE_PAGE_SIZE];
} file_browser_t;

/* Bounded pages in filesystem order. Every scan closes its directory handle.
   Return 0 or an errno value; do not silently truncate filenames or paths. */
int file_browser_scan(file_browser_t *browser, const char *root);
int file_browser_open(file_browser_t *browser, size_t index);
void file_browser_parent(file_browser_t *browser);
int file_browser_path(const file_browser_t *browser, const char *root,
                      const char *name, char out[FILE_PATH_MAX]);
bool file_is_nes(const char *name);
