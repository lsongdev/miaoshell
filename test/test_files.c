#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "apps/files/file_browser.h"

int main(void)
{
    char root[] = "/tmp/xiaomiao-files-XXXXXX";
    assert(mkdtemp(root));
    char path[FILE_PATH_MAX];
    for (int i = 0; i < 19; ++i) {
        snprintf(path, sizeof(path), "%s/game-%02d.NES", root, i);
        FILE *fp = fopen(path, "wb"); assert(fp); fclose(fp);
    }
    snprintf(path, sizeof(path), "%s/subfolder", root); assert(!mkdir(path, 0700));
    snprintf(path, sizeof(path), "%s/._resource.nes", root);
    FILE *fp = fopen(path, "wb"); assert(fp); fclose(fp);
    snprintf(path, sizeof(path), "%s/escape", root); assert(!symlink("/", path));
    file_browser_t b = {0};
    unsigned files = 0, dirs = 0, seen = 0;
    do {
        assert(!file_browser_scan(&b, root));
        assert(b.count <= FILE_PAGE_SIZE);
        for (size_t i = 0; i < b.count; ++i) {
            if (b.entries[i].directory) ++dirs;
            else {
                assert(file_is_nes(b.entries[i].name)); ++files;
                int number = -1; assert(sscanf(b.entries[i].name, "game-%d.NES", &number) == 1);
                assert(number >= 0 && number < 19 && !(seen & (1u << number)));
                seen |= 1u << number;
            }
        }
        b.offset += FILE_PAGE_SIZE;
    } while (b.more);
    assert(files == 19 && dirs == 1 && seen == (1u << 19) - 1);
    assert(!file_is_nes("nes") && !file_is_nes("x.nes.zip") && !file_is_nes(".nes"));
    b.offset = 0;
    do {
        assert(!file_browser_scan(&b, root));
        bool found = false;
        for (size_t i = 0; i < b.count; ++i) {
            if (b.entries[i].directory) {
                assert(!file_browser_open(&b, i)); found = true; break;
            }
        }
        if (found) break;
        assert(b.more); b.offset += FILE_PAGE_SIZE;
    } while (1);
    assert(!strcmp(b.directory, "subfolder"));
    assert(!file_browser_scan(&b, root) && b.count == 0);
    assert(file_browser_path(&b, root, "../escape", path) == EINVAL);
    assert(file_browser_path(&b, root, "/etc", path) == EINVAL);
    file_browser_parent(&b); assert(!b.directory[0] && !b.offset);
    file_browser_parent(&b); assert(!b.directory[0]);
    memset(b.directory, 'a', sizeof(b.directory) - 1);
    assert(file_browser_path(&b, root, "game.nes", path) == ENAMETOOLONG);
    b = (file_browser_t){0};
    assert(file_browser_scan(&b, "/nonexistent-xiaomiao-path") == ENOENT && b.count == 0);
    for (int i = 0; i < 19; ++i) {
        snprintf(path, sizeof(path), "%s/game-%02d.NES", root, i); assert(!unlink(path));
    }
    snprintf(path, sizeof(path), "%s/subfolder", root); assert(!rmdir(path));
    snprintf(path, sizeof(path), "%s/._resource.nes", root); assert(!unlink(path));
    snprintf(path, sizeof(path), "%s/escape", root); assert(!unlink(path));
    assert(!rmdir(root));
    puts("File browser pagination, folders, path limits and error tests passed");
}
