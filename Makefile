PIO ?= pio
ENV ?= xiaomiao
PORT ?=
BAUD ?= 115200
CC ?= cc
BUILD_DIR ?= .pio/host
FIRMWARE_ENVS = xiaomiao folotoy matrixbit m5stick-c basic

PORT_ARG = $(if $(strip $(PORT)),--upload-port "$(PORT)")
MONITOR_PORT_ARG = $(if $(strip $(PORT)),--port "$(PORT)")
TEST_SOURCES = test/test_logic.c src/services/countdown.c src/services/stopwatch.c src/services/wifi_policy.c src/services/morse.c src/games/snake.c src/games/twenty48.c src/ui/input.c src/ui/keyboard.c ../tinybutton/src/tinybutton.c

MENU_SOURCES = $(shell find ../tinymenu/src -name '*.c')
UI_TEST_SOURCES = src/ui/keyboard.c test/test_ui.c src/ui/shell.c src/ui/widgets.c src/hal/display.c src/ui/appearance.c src/ui/apps/settings_app.c src/ui/apps/wifi_app.c src/ui/apps/mqtt_app.c src/ui/apps/clock_app.c src/ui/apps/timer_app.c src/ui/apps/stopwatch_app.c src/services/stopwatch.c src/services/countdown.c src/services/wifi_policy.c $(MENU_SOURCES)
NES_SOURCES = $(wildcard lib/nofrendo/src/nes/*.c) $(wildcard lib/nofrendo/src/mappers/*.c) src/emulators/nes_image.c src/emulators/nes_rom.c src/emulators/nes_player.c
NES_TEST_FLAGS = -std=gnu11 -Wall -Wextra -Wno-unused-parameter -Wno-unused-variable -Wno-unused-function -Wno-format -Wno-sign-compare -fsanitize=address,undefined -Ilib/nofrendo/src -Isrc

.PHONY: all build build-all test-boards flash monitor flash-monitor test test-nes clean help
.DEFAULT_GOAL := help

all: test build ## Run host tests, then build the firmware

build: ## Build the firmware
	$(PIO) run -e "$(ENV)"

build-all: ## Build all tinymenu example hardware targets
	$(PIO) run $(foreach env,$(FIRMWARE_ENVS),-e $(env))

flash: ## Build and upload the firmware (PORT=/dev/cu.xxx optional)
	$(PIO) run -e "$(ENV)" -t upload $(PORT_ARG)

monitor: ## Open the serial monitor
	$(PIO) device monitor -b $(BAUD) $(MONITOR_PORT_ARG)

flash-monitor: flash monitor ## Upload, then open the serial monitor

test: ## Run host logic and UI rendering tests
	@mkdir -p "$(BUILD_DIR)"
	$(CC) -I../tinybutton/src -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined $(TEST_SOURCES) -lm -o "$(BUILD_DIR)/logic-tests"
	"$(BUILD_DIR)/logic-tests"
	$(CC) -std=gnu11 -Wall -Wextra -Werror -Wno-unused-parameter -fsanitize=address,undefined -Itest/host -Iinclude -Isrc -I../tinybutton/src -I../tinymenu/src $(UI_TEST_SOURCES) -lm -o "$(BUILD_DIR)/ui-tests"
	"$(BUILD_DIR)/ui-tests" "$(BUILD_DIR)"
	$(CC) -std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined -Itest/host -Isrc -Iinclude -I../tinybutton/src -I../tinymenu/src test/test_wifi_ui.c src/ui/apps/wifi_app.c src/services/wifi_policy.c -o "$(BUILD_DIR)/wifi-ui-tests"
	"$(BUILD_DIR)/wifi-ui-tests"
	$(CC) -std=gnu11 -Wall -Wextra -Werror -Wno-unused-parameter -fsanitize=address,undefined -Itest/host -Isrc -Iinclude -I../tinybutton/src -I../tinymenu/src test/test_sensors.c src/ui/apps/sensor_apps.c $(MENU_SOURCES) -lm -o "$(BUILD_DIR)/sensor-tests"
	"$(BUILD_DIR)/sensor-tests" "$(BUILD_DIR)"
	$(CC) -std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined -Isrc test/test_files.c src/services/file_browser.c -o "$(BUILD_DIR)/file-tests"
	"$(BUILD_DIR)/file-tests"
	$(CC) -std=gnu11 -Wall -Wextra -Werror -Itest/host -Iinclude -Isrc -I../tinybutton/src -I../tinymenu/src -fsanitize=address,undefined -DSDCARD_ROOT='"$(BUILD_DIR)/files-ui-card"' test/test_files_ui.c src/ui/apps/files_app.c src/services/file_browser.c -o "$(BUILD_DIR)/files-ui-tests"
	"$(BUILD_DIR)/files-ui-tests"

test-nes: ## Check retained NES code separately (not included in firmware)
	@mkdir -p "$(BUILD_DIR)"
	$(CC) $(NES_TEST_FLAGS) -include test/nes_alloc.h test/test_nes.c $(NES_SOURCES) -lm -o "$(BUILD_DIR)/nes-tests"
	UBSAN_OPTIONS=halt_on_error=1 "$(BUILD_DIR)/nes-tests"
	$(CC) $(NES_TEST_FLAGS) -Itest/host -Iinclude -I../tinybutton/src -I../tinymenu/src -DSDCARD_ROOT='"$(BUILD_DIR)/sdcard-test"' test/test_emulator_ui.c src/ui/apps/files_app.c src/ui/apps/emulator_app.c src/services/file_browser.c $(NES_SOURCES) -lm -o "$(BUILD_DIR)/emulator-ui-tests"
	UBSAN_OPTIONS=halt_on_error=1 "$(BUILD_DIR)/emulator-ui-tests"

clean: ## Remove build output
	$(PIO) run -e "$(ENV)" -t clean
	rm -rf "$(BUILD_DIR)"

help: ## List targets
	@grep -E '^[a-z-]+:.*## ' $(MAKEFILE_LIST) | awk -F':.*## ' '{printf "  %-14s %s\n", $$1, $$2}'

test-boards: ## Test limited-button input and render every board UI on host
	@mkdir -p "$(BUILD_DIR)"
	@set -e; for board in FOLOTOY MATRIXBIT M5STICKC SSD1306; do \
	    mkdir -p "$(BUILD_DIR)/$$board"; \
	    $(CC) -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -DBOARD_$$board=1 -Iinclude -Isrc -I../tinybutton/src test/test_limited_input.c src/ui/limited_input.c ../tinybutton/src/tinybutton.c -o "$(BUILD_DIR)/$$board/input-tests"; \
	    "$(BUILD_DIR)/$$board/input-tests"; \
	    $(CC) -std=gnu11 -Wall -Wextra -Werror -Wno-unused-parameter -fsanitize=address,undefined -DBOARD_$$board=1 -Itest/host -Iinclude -Isrc -I../tinybutton/src -I../tinymenu/src $(filter-out test/test_ui.c,$(UI_TEST_SOURCES)) test/test_board_ui.c -lm -o "$(BUILD_DIR)/$$board/ui-tests"; \
	    "$(BUILD_DIR)/$$board/ui-tests" "$(BUILD_DIR)/$$board"; \
	done
