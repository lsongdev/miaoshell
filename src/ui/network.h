#pragma once
#include "services/wifi_manager.h"

#ifdef __cplusplus
extern "C" {
#endif

/* UI-task snapshot, refreshed once per shell tick. Borrow until the next tick. */
const wifi_snapshot_t *shell_wifi(void);

#ifdef __cplusplus
}
#endif
