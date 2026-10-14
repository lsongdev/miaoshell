PIO ?= pio
ENV ?= xiaomiao
PORT ?=
BAUD ?= 115200
CC ?= cc
BUILD_DIR ?= .pio/host

PORT_ARG = $(if $(strip $(PORT)),--upload-port "$(PORT)")
MONITOR_PORT_ARG = $(if $(strip $(PORT)),--port "$(PORT)")
TEST_SOURCES = test/test_logic.c src/services/wifi_policy.c src/services/morse.c src/games/snake.c src/games/twenty48.c src/ui/input.c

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

test: ## Run host-side logic tests
	@mkdir -p "$(BUILD_DIR)"
	$(CC) -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined $(TEST_SOURCES) -lm -o "$(BUILD_DIR)/logic-tests"
	"$(BUILD_DIR)/logic-tests"

clean: ## Remove build output
	$(PIO) run -e "$(ENV)" -t clean
	rm -rf "$(BUILD_DIR)"

help: ## List targets
	@grep -E '^[a-z-]+:.*## ' $(MAKEFILE_LIST) | awk -F':.*## ' '{printf "  %-14s %s\n", $$1, $$2}'
