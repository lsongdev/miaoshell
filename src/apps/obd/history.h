#pragma once
#include "vehicle.h"

/* UI-task history for the overview readings and the most recently opened PID. */
void obd_history_reset(uint32_t now);
void obd_history_select(unsigned metric, uint32_t now);
void obd_history_update(uint32_t now, const Reading *dashboard, int metric, const Reading *selected);
void obd_history_draw(unsigned metric, unsigned precision, const char *name, const char *current);
