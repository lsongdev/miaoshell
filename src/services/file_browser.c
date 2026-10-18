#include "file_browser.h"
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

static bool component_valid(const char *name)
{
    return name && name[0] && strcmp(name, ".") && strcmp(name, "..") &&
        !strchr(name, '/') && !strchr(name, '\\') && strlen(name) <= FILE_NAME_MAX;
}

bool file_is_nes(const char *name)
{
    size_t n = name ? strlen(name) : 0;
    return n > 4 && !strcasecmp(name + n - 4, ".nes");
}

int file_browser_path(const file_browser_t *b, const char *root,
                      const char *name, char out[FILE_PATH_MAX])
{
    if (!b || !root || !out || (name && !component_valid(name))) return EINVAL;
    /* The directory is maintained by open/parent, never accepted from a file. */
    int n = snprintf(out, FILE_PATH_MAX, "%s%s%s%s%s", root,
        b->directory[0] ? "/" : "", b->directory,
        name ? "/" : "", name ? name : "");
    return n < 0 || n >= FILE_PATH_MAX ? ENAMETOOLONG : 0;
}

int file_browser_scan(file_browser_t *b, const char *root)
{
    b->count = 0;
    b->more = false;
    char path[FILE_PATH_MAX];
    int err = file_browser_path(b, root, NULL, path);
    if (err) return err;
    DIR *dir = opendir(path);
    if (!dir) return errno ? errno : EIO;
    size_t seen = 0;
    struct dirent *entry;
    for (;;) {
        errno = 0;
        entry = readdir(dir);
        if (!entry) { err = errno; break; }
        if (entry->d_name[0] == '.' || !component_valid(entry->d_name)) continue;
        if (file_browser_path(b, root, entry->d_name, path)) continue;
        struct stat st;
#ifdef ESP_PLATFORM
        /* FAT has no symlinks; IDF's FAT VFS provides stat, not lstat. */
        if (stat(path, &st)) { err = errno ? errno : EIO; break; }
#else
        if (lstat(path, &st)) { err = errno ? errno : EIO; break; }
#endif
        if (!S_ISDIR(st.st_mode) && !S_ISREG(st.st_mode)) continue;
        if (seen++ < b->offset) continue;
        if (b->count == FILE_PAGE_SIZE) { b->more = true; break; }
        file_entry_t *dst = &b->entries[b->count++];
        memcpy(dst->name, entry->d_name, strlen(entry->d_name) + 1);
        dst->directory = S_ISDIR(st.st_mode);
    }
    if (closedir(dir) && !err) err = errno ? errno : EIO;
    if (err) { b->count = 0; b->more = false; }
    return err;
}

int file_browser_open(file_browser_t *b, size_t index)
{
    if (index >= b->count || !b->entries[index].directory) return EINVAL;
    const char *name = b->entries[index].name;
    if (!component_valid(name)) return EINVAL;
    size_t old = strlen(b->directory), n = strlen(name);
    if (old + (old ? 1 : 0) + n >= sizeof(b->directory)) return ENAMETOOLONG;
    if (old) b->directory[old++] = '/';
    memcpy(b->directory + old, name, n + 1);
    b->offset = 0;
    return 0;
}

void file_browser_parent(file_browser_t *b)
{
    char *slash = strrchr(b->directory, '/');
    if (slash) *slash = 0;
    else b->directory[0] = 0;
    b->offset = 0;
}
