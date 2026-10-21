#pragma once
#include <stddef.h>
int xTaskCreate(void (*task)(void *), const char *name, unsigned stack, void *arg, unsigned priority, void *handle);
void vTaskDelete(void *handle);
