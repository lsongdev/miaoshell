#include "usage_view.h"
#include <stdio.h>

void usage_reset_text(int64_t reset_at, int64_t now, char *text, size_t size)
{
    if (!reset_at || now < 1700000000) snprintf(text, size, "--");
    else if (reset_at <= now) snprintf(text, size, "now");
    else {
        int64_t seconds = reset_at - now;
        if (seconds < 60) snprintf(text, size, "%llds", (long long)seconds);
        else if (seconds < 3600) snprintf(text, size, "%lldm", (long long)(seconds / 60));
        else snprintf(text, size, "%lldh", (long long)(seconds / 3600));
    }
}
