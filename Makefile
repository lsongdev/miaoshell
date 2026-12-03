PIO ?= pio
ENV ?= xiaomiao
PORT ?=
BAUD ?= 115200
CC ?= cc
BUILD_DIR ?= .pio/host
HOST_CFLAGS ?= -std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined
# Firmware uses ESP-IDF's cJSON; host regressions use the system cJSON package.
ifeq ($(shell uname -s),Darwin)
CJSON_PREFIX ?= $(shell brew --prefix cjson 2>/dev/null)
CJSON_CFLAGS ?= -I$(CJSON_PREFIX)/include/cjson
CJSON_LIBS ?= -L$(CJSON_PREFIX)/lib -lcjson
else
CJSON_CFLAGS ?= -I/usr/include/cjson
CJSON_LIBS ?= -lcjson
endif
HOST_CPPFLAGS = $(CJSON_CFLAGS) -Itest/host -Iinclude -Isrc -I../tinybutton/src -I../tinymenu/src
FIRMWARE_ENVS = xiaomiao folotoy matrixbit m5stick-c m5stack-core

PORT_ARG = $(if $(strip $(PORT)),--upload-port "$(PORT)")
MONITOR_PORT_ARG = $(if $(strip $(PORT)),--port "$(PORT)")
TEST_SOURCES = \
    test/test_logic.c \
    src/apps/timer/countdown.c \
    src/apps/stopwatch/stopwatch.c \
    src/services/wifi_policy.c \
    src/apps/morse/morse.c \
    src/apps/snake/snake.c \
    src/apps/2048/twenty48.c \
    src/ui/input.c \
    ../tinybutton/src/tinybutton.c

MENU_SOURCES = $(shell find ../tinymenu/src -name '*.c')
UI_SOURCES = \
    src/ui/shell.c \
    src/ui/widgets.c \
    src/hal/display/display.c \
    src/ui/appearance.c \
    src/apps/registry.c \
    src/apps/kimi/app.c \
    src/apps/kimi/usage.c \
    src/apps/codex/app.c \
    src/apps/codex/usage.c \
    src/apps/shared/usage_view.c \
    src/apps/settings/app.c \
    src/apps/wifi/app.c \
    src/apps/mqtt/app.c \
    src/apps/obd/app.c \
    src/apps/obd/history.c \
    src/apps/obd/obd_protocol.c \
    src/apps/clock/app.c \
    src/apps/timer/app.c \
    src/apps/stopwatch/app.c \
    src/apps/stopwatch/stopwatch.c \
    src/apps/timer/countdown.c \
    src/services/wifi_policy.c \
    $(MENU_SOURCES)
NES_SOURCES = \
    $(wildcard lib/nofrendo/src/nes/*.c) \
    $(wildcard lib/nofrendo/src/mappers/*.c) \
    src/apps/nes/nes_image.c \
    src/apps/nes/nes_rom.c \
    src/apps/nes/nes_player.c
GAME_UI_SOURCES = \
    test/test_game_layout.c \
    src/apps/sound/app.c \
    src/apps/morse/app.c \
    src/apps/morse/morse.c \
    src/apps/snake/app.c \
    src/apps/2048/app.c \
    src/apps/shared/game_feedback.c \
    src/apps/snake/snake.c \
    src/apps/2048/twenty48.c
NES_TEST_FLAGS = -std=gnu11 -Wall -Wextra -Wno-unused-parameter -Wno-unused-variable -Wno-unused-function -Wno-format -Wno-sign-compare -fsanitize=address,undefined -Ilib/nofrendo/src -Isrc

.PHONY: all check build build-all test-boards flash monitor flash-monitor test test-nes clean help
.DEFAULT_GOAL := help

all: test build ## Run host tests, then build the firmware

check: test test-boards test-core-panel test-nes ## Run all host regressions, including retained NES code

build: ## Build the firmware
	$(PIO) run -e "$(ENV)"

build-all: ## Build all supported hardware targets
	$(PIO) run $(foreach env,$(FIRMWARE_ENVS),-e $(env))

flash: ## Build and upload the firmware (PORT=/dev/cu.xxx optional)
	$(PIO) run -e "$(ENV)" -t upload $(PORT_ARG)

monitor: ## Open the serial monitor
	$(PIO) device monitor -b $(BAUD) $(MONITOR_PORT_ARG)

flash-monitor: flash monitor ## Upload, then open the serial monitor

test: test-kimi test-codex test-obd ## Run host logic and UI rendering tests
	@mkdir -p "$(BUILD_DIR)"
	$(CC) -Isrc -I../tinybutton/src -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined $(TEST_SOURCES) -lm -o "$(BUILD_DIR)/logic-tests"
	"$(BUILD_DIR)/logic-tests"
	$(CC) $(HOST_CFLAGS) $(HOST_CPPFLAGS) -Wno-unused-parameter test/test_ui.c $(UI_SOURCES) $(CJSON_LIBS) -lm -o "$(BUILD_DIR)/ui-tests"
	"$(BUILD_DIR)/ui-tests" "$(BUILD_DIR)"
	$(CC) $(HOST_CFLAGS) $(HOST_CPPFLAGS) -Wno-unused-parameter $(UI_SOURCES) test/test_navigation.c $(CJSON_LIBS) -lm -o "$(BUILD_DIR)/navigation-tests"
	"$(BUILD_DIR)/navigation-tests" "$(BUILD_DIR)"
	$(CC) $(HOST_CFLAGS) $(HOST_CPPFLAGS) test/test_wifi_ui.c src/apps/wifi/app.c src/services/wifi_policy.c -o "$(BUILD_DIR)/wifi-ui-tests"
	"$(BUILD_DIR)/wifi-ui-tests"
	$(CC) $(HOST_CFLAGS) $(HOST_CPPFLAGS) -Wno-unused-parameter test/test_sensors.c src/apps/shared/sensor_view.c src/apps/light/app.c src/apps/temperature/app.c $(MENU_SOURCES) -lm -o "$(BUILD_DIR)/sensor-tests"
	"$(BUILD_DIR)/sensor-tests" "$(BUILD_DIR)"
	$(CC) -std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined -Isrc test/test_files.c src/apps/files/file_browser.c -o "$(BUILD_DIR)/file-tests"
	"$(BUILD_DIR)/file-tests"
	$(CC) $(HOST_CFLAGS) $(HOST_CPPFLAGS) -DSDCARD_ROOT='"$(BUILD_DIR)/files-ui-card"' test/test_files_ui.c src/apps/files/app.c src/apps/files/file_browser.c -o "$(BUILD_DIR)/files-ui-tests"
	"$(BUILD_DIR)/files-ui-tests"
	$(CC) $(HOST_CFLAGS) $(HOST_CPPFLAGS) $(GAME_UI_SOURCES) -o "$(BUILD_DIR)/game-layout-tests"
	"$(BUILD_DIR)/game-layout-tests"
	$(CC) $(HOST_CFLAGS) $(HOST_CPPFLAGS) -DBOARD_FOLOTOY=1 $(GAME_UI_SOURCES) -o "$(BUILD_DIR)/folotoy-game-layout-tests"
	"$(BUILD_DIR)/folotoy-game-layout-tests"
	$(CC) $(HOST_CFLAGS) $(HOST_CPPFLAGS) -DBOARD_M5STACK_CORE=1 $(GAME_UI_SOURCES) -o "$(BUILD_DIR)/m5stack-core-game-layout-tests"
	"$(BUILD_DIR)/m5stack-core-game-layout-tests"

test-nes: ## Check retained NES code separately (not included in firmware)
	@mkdir -p "$(BUILD_DIR)"
	$(CC) $(NES_TEST_FLAGS) -include test/nes_alloc.h test/test_nes.c $(NES_SOURCES) -lm -o "$(BUILD_DIR)/nes-tests"
	UBSAN_OPTIONS=halt_on_error=1 "$(BUILD_DIR)/nes-tests"
	$(CC) $(NES_TEST_FLAGS) -Itest/host -Iinclude -I../tinybutton/src -I../tinymenu/src -DSDCARD_ROOT='"$(BUILD_DIR)/sdcard-test"' test/test_emulator_ui.c src/apps/files/app.c src/apps/nes/app.c src/apps/files/file_browser.c $(NES_SOURCES) -lm -o "$(BUILD_DIR)/emulator-ui-tests"
	UBSAN_OPTIONS=halt_on_error=1 "$(BUILD_DIR)/emulator-ui-tests"

clean: ## Remove build output
	$(PIO) run -e "$(ENV)" -t clean
	rm -rf "$(BUILD_DIR)"

help: ## List targets
	@grep -E '^[a-z-]+:.*## ' $(MAKEFILE_LIST) | awk -F':.*## ' '{printf "  %-14s %s\n", $$1, $$2}'

test-boards: ## Test limited-button input and render every board UI on host
	@mkdir -p "$(BUILD_DIR)"
	@set -e; for board in FOLOTOY MATRIXBIT M5STICKC M5STACK_CORE; do \
	    mkdir -p "$(BUILD_DIR)/$$board"; \
	    $(CC) -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -DBOARD_$$board=1 -Iinclude -Isrc -I../tinybutton/src test/test_limited_input.c src/ui/limited_input.c ../tinybutton/src/tinybutton.c -o "$(BUILD_DIR)/$$board/input-tests"; \
	    "$(BUILD_DIR)/$$board/input-tests"; \
	    $(CC) $(HOST_CFLAGS) $(HOST_CPPFLAGS) -Wno-unused-parameter -DBOARD_$$board=1 $(UI_SOURCES) test/test_board_ui.c $(CJSON_LIBS) -lm -o "$(BUILD_DIR)/$$board/ui-tests"; \
	    "$(BUILD_DIR)/$$board/ui-tests" "$(BUILD_DIR)/$$board"; \
	done

.PHONY: test-core-panel
test-core-panel: ## Simulate Core TN/IPS panel, shared SPI and partial refreshes
	@mkdir -p "$(BUILD_DIR)"
	$(CC) $(HOST_CFLAGS) -Itest/host/panel -Itest/host -Isrc -DBOARD_M5STACK_CORE=1 test/test_core_panel.c src/hal/spi_bus.c src/hal/display/lcd_panel.c -o "$(BUILD_DIR)/core-panel-tests"
	"$(BUILD_DIR)/core-panel-tests" tn
	"$(BUILD_DIR)/core-panel-tests" ips

.PHONY: test-obd
test-obd: ## Test OBD payloads, decoding and endpoint validation
	@mkdir -p "$(BUILD_DIR)"
	$(CC) $(HOST_CFLAGS) -Isrc/apps/obd test/test_obd_protocol.c src/apps/obd/obd_protocol.c -lm -o "$(BUILD_DIR)/obd-tests"
	"$(BUILD_DIR)/obd-tests"

.PHONY: test-kimi
test-kimi: ## Test Kimi billing parsing and app interactions
	@mkdir -p "$(BUILD_DIR)"
	$(CC) $(HOST_CFLAGS) $(HOST_CPPFLAGS) test/test_kimi.c src/apps/kimi/usage.c src/apps/shared/usage_view.c $(CJSON_LIBS) -lm -o "$(BUILD_DIR)/kimi-tests"
	"$(BUILD_DIR)/kimi-tests"
	$(CC) $(HOST_CFLAGS) $(HOST_CPPFLAGS) test/test_kimi_ui.c src/apps/kimi/app.c src/apps/kimi/usage.c src/apps/shared/usage_view.c $(CJSON_LIBS) -lm -o "$(BUILD_DIR)/kimi-ui-tests"
	"$(BUILD_DIR)/kimi-ui-tests"
	$(CC) $(HOST_CFLAGS) -Itest/host/kimi $(HOST_CPPFLAGS) -DKIMI_INITIAL_TOKEN='""' test/test_kimi_client.c src/apps/kimi/client.c src/apps/shared/usage_http.c src/apps/kimi/usage.c src/apps/shared/usage_view.c $(CJSON_LIBS) -lm -o "$(BUILD_DIR)/kimi-client-tests"
	"$(BUILD_DIR)/kimi-client-tests"

.PHONY: test-codex
test-codex: ## Test Codex quotas, credentials and native menus
	@mkdir -p "$(BUILD_DIR)"
	$(CC) $(HOST_CFLAGS) $(HOST_CPPFLAGS) test/test_codex.c src/apps/codex/usage.c $(CJSON_LIBS) -lm -o "$(BUILD_DIR)/codex-tests"
	"$(BUILD_DIR)/codex-tests"
	$(CC) $(HOST_CFLAGS) $(HOST_CPPFLAGS) test/test_codex_ui.c src/apps/codex/app.c src/apps/codex/usage.c src/apps/shared/usage_view.c $(CJSON_LIBS) -lm -o "$(BUILD_DIR)/codex-ui-tests"
	"$(BUILD_DIR)/codex-ui-tests"
	$(CC) $(HOST_CFLAGS) -Itest/host/kimi $(HOST_CPPFLAGS) -DCODEX_INITIAL_TOKEN='""' -DCODEX_INITIAL_ACCOUNT='""' test/test_codex_client.c src/apps/codex/client.c src/apps/shared/usage_http.c src/apps/codex/usage.c $(CJSON_LIBS) -lm -o "$(BUILD_DIR)/codex-client-tests"
	"$(BUILD_DIR)/codex-client-tests"
