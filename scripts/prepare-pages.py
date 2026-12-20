#!/usr/bin/env python3
"""Build a Pages artifact from website source and the latest published Release."""
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

REPO = "lsongdev/miaoshell"
ROOT = Path(__file__).resolve().parents[1]
BOARDS = ("xiaomiao", "folotoy", "matrixbit", "m5stick-c", "m5stack-core")


def gh(*args):
    return subprocess.check_output(["gh", *args], text=True)


def main(out):
    release = json.loads(gh("api", f"repos/{REPO}/releases/latest"))
    tag = release["tag_name"]
    match = re.fullmatch(r"nightly-(\d{8})-[a-f0-9]{7}", tag)
    if not match:
        raise SystemExit(f"Unsupported firmware tag {tag}")
    date = match[1]
    indexed = {a["name"]: a for a in release["assets"] if a["state"] == "uploaded"}
    assets = {}
    if out.exists():
        raise SystemExit(f"Output already exists: {out}")
    out.parent.mkdir(parents=True, exist_ok=True)
    # Only explicitly selected web files and matching verified assets are published.
    with tempfile.TemporaryDirectory(dir=out.parent) as temporary:
        site = Path(temporary) / "site"
        fw = site / "firmware"
        fw.mkdir(parents=True)
        shutil.copy(ROOT / "docs/index.html", site)
        shutil.copytree(ROOT / "docs/web", site / "web")
        for board in BOARDS:
            name = f"miaoshell-{board}-{date}.bin"
            asset = indexed.get(name)
            if not asset or not re.fullmatch(r"sha256:[0-9a-f]{64}", asset.get("digest") or ""):
                raise SystemExit(f"Release {tag} missing asset or SHA-256: {name}")
            gh("release", "download", tag, "--repo", REPO, "--pattern", name, "--dir", str(fw))
            data = (fw / name).read_bytes()
            digest = hashlib.sha256(data).hexdigest()
            chip = 5 if board == "folotoy" else 0
            size_limit = 0x300000 if chip == 5 else 0x140000
            if (len(data) != asset["size"] or digest != asset["digest"][7:]
                or not 24 <= len(data) <= size_limit or data[0] != 0xE9
                or int.from_bytes(data[12:14], "little") != chip):
                raise SystemExit(f"Release asset verification failed: {name}")
            assets[board] = dict(name=name, sha256=digest, size=len(data))
        # Older releases remain available for app-only upgrades. A release
        # advertising any install kit must supply and verify all five.
        if any(name.endswith("-flash-kit.json") for name in indexed):
            for board in BOARDS:
                name = f"miaoshell-{board}-{date}-flash-kit.json"
                asset = indexed.get(name)
                if not asset or not re.fullmatch(r"sha256:[0-9a-f]{64}", asset.get("digest") or ""):
                    raise SystemExit(f"Release {tag} missing install kit or SHA-256: {name}")
                if not 0 < asset["size"] <= 65536:
                    raise SystemExit(f"Invalid install kit size: {name}")
                gh("release", "download", tag, "--repo", REPO, "--pattern", name, "--dir", str(fw))
                data = (fw / name).read_bytes()
                digest = hashlib.sha256(data).hexdigest()
                if len(data) != asset["size"] or digest != asset["digest"][7:]:
                    raise SystemExit(f"Install kit verification failed: {name}")
                assets[board]["install"] = dict(name=name, sha256=digest, size=len(data))
        (fw / "index.json").write_text(json.dumps(dict(tag=tag, assets=assets), indent=2) + "\n")
        (site / ".nojekyll").touch()
        site.rename(out.resolve())
    print(f"Prepared {tag}: {len(assets)} verified firmware images")


if __name__ == "__main__":
    main(Path(sys.argv[1] if len(sys.argv) > 1 else "_site").resolve())
