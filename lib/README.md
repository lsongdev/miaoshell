# Third-party source code

nofrendo/ contains the retained NES core. Its origin, license and local changes
are documented in nofrendo/README.md. The default firmware excludes this library.
NES application, ROM loading and platform adaptation live in src/apps/nes/.
Run make test-nes to check the retained code without enabling it in firmware.

The active UI/input dependencies, tinymenu and tinybutton, are sibling projects
referenced by platformio.ini; application code belongs in src/, not lib/.
