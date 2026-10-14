# Stamp FIRMWARE_VERSION from `git describe`; falls back to "dev" outside Git.
import subprocess

Import("env")

try:
    version = subprocess.check_output(
        ["git", "describe", "--tags", "--always", "--dirty"],
        cwd=env.subst("$PROJECT_DIR"), stderr=subprocess.DEVNULL, text=True).strip()
except (OSError, subprocess.CalledProcessError):
    version = ""

env.Append(CPPDEFINES=[("FIRMWARE_VERSION", env.StringifyMacro(version or "dev"))])
