#pragma once
#include "driver/spi_master.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SHARED_SPI_HOST SPI2_HOST
/* Boot/UI task owns initialization. LCD and SD attach separate devices. */
esp_err_t shared_spi_init(void);

#ifdef __cplusplus
}
#endif
