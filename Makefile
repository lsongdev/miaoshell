PIO ?= pio
ENV ?= xiaomiao
PORT ?=
BAUD ?= 115200
CC ?= cc
BUILD_DIR ?= .pio/host

PORT_ARG = $(if $(strip $(PORT)),--upload-port "$(PORT)")
MONITOR_PORT_ARG = $(if $(strip $(PORT)),--port "$(PORT)")
TEST_SOURCES = test/test_logic.c src/services/countdown.c src/services/stopwatch.c src/services/wifi_policy.c src/services/morse.c src/games/snake.c src/games/twenty48.c src/ui/input.c src/ui/keyboard.c ../tinybutton/src/tinybutton.c

MENU_SOURCES = $(shell find ../tinymenu/src -name '*.c')
UI_TEST_SOURCES = src/ui/keyboard.c test/test_ui.c src/ui/shell.c src/ui/widgets.c src/hal/display.c src/ui/appearance.c src/ui/apps/appearance_app.c src/ui/apps/wifi_app.c src/ui/apps/mqtt_app.c src/ui/apps/clock_app.c src/ui/apps/timer_app.c src/ui/apps/stopwatch_app.c src/services/stopwatch.c src/services/countdown.c src/services/wifi_policy.c $(MENU_SOURCES)

.PHONY: all build flash monitor flash-monitor test clean help
.DEFAULT_GOAL := help

all: test build ## Run host tests, then build the firmware

build: ## Build the firmware
	$(PIO) run -e "$(ENV)"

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

clean: ## Remove build output
	$(PIO) run -e "$(ENV)" -t clean
	rm -rf "$(BUILD_DIR)"

help: ## List targets
	@grep -E '^[a-z-]+:.*## ' $(MAKEFILE_LIST) | awk -F':.*## ' '{printf "  %-14s %s\n", $$1, $$2}'
