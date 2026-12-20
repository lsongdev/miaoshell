"""Package the exact PlatformIO upload segments for the browser installer."""
import base64
import hashlib
import json
from pathlib import Path

Import("env")  # provided by PlatformIO/SCons

app = env.subst("$BUILD_DIR/${PROGNAME}.bin")
extras = [(int(env.subst(str(offset)), 0), env.subst(path))
          for offset, path in env.get("FLASH_EXTRA_IMAGES", [])]


def package(source, target, env):
    boot = 0 if env.BoardConfig().get("build.mcu") == "esp32c3" else 0x1000
    if sorted(offset for offset, _ in extras) != [boot, 0x8000, 0xe000]:
        raise ValueError("Unexpected upload layout; the browser installer must be reviewed")
    if int(env.subst("$ESP32_APP_OFFSET"), 0) != 0x10000:
        raise ValueError("Unexpected application offset")
    kit = {
        "version": 1,
        "board": env.subst("$PIOENV"),
        "appSha256": hashlib.sha256(Path(app).read_bytes()).hexdigest(),
        "parts": [{"address": address, "data": base64.b64encode(Path(path).read_bytes()).decode("ascii")}
                  for address, path in sorted(extras)],
    }
    Path(env.subst("$BUILD_DIR/flash-kit.json")).write_text(json.dumps(kit) + "\n")


env.AddCustomTarget("flash-kit", [app, *(path for _, path in extras)], package,
                    "Flash kit", "Package bootloader, partition table and startup data")
