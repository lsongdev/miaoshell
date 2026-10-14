#pragma once

#define FIRMWARE_NAME "XiaoMiao Shell"
#ifndef FIRMWARE_VERSION
#define FIRMWARE_VERSION "dev"  /* Normally set by scripts/version.py. */
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Bring up drivers, services and the UI. Call once from Arduino setup(). */
void firmware_init(void);
/* Run one UI iteration. Call repeatedly from Arduino loop(). */
void firmware_loop(void);

#ifdef __cplusplus
}
#endif
