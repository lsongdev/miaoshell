# Host regressions

Run make check for all logic, UI, board-input and retained NES tests.
Run make test, make test-boards or make test-nes for individual groups.
All groups use AddressSanitizer and UndefinedBehaviorSanitizer.
`make test-core-panel` runs the real Core LCD/shared-SPI code against a simulated
TN/IPS panel, checking revision detection, SD bus reuse, RGB565 byte order, exact
2x scaling, partial/bottom-row refreshes and independent backlight PWM.
`make test-boards` includes the Core 160x120 viewport and three-button input;
game and audio page bounds for that viewport are also checked by `make test`.

test_*.c files are executable scenarios. host/ contains minimal SDK stand-ins;
host/ui_fixture.h provides the shared fake panel, services and input helpers for
real Shell rendering tests. Tests do not include other test entry points.
Rendered PPM previews are written to .pio/host/ and its board subdirectories.

Application algorithms compile directly from src/apps/<app_name>/. Firmware
services and drivers use test doubles only at hardware/SDK boundaries. Real bus
timing, power behavior and Wi-Fi/MQTT reliability still require device testing.
