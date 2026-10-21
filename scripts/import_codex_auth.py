#!/usr/bin/env python3
"""Provision an ESP32 build from Codex's ChatGPT login, without printing secrets."""
import argparse
import json
import os
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--auth", type=Path, default=Path.home() / ".codex/auth.json")
    parser.add_argument("--output", type=Path, default=Path(__file__).resolve().parents[1] / "include/CodexConfig.h")
    args = parser.parse_args()
    try:
        data = json.loads(args.auth.expanduser().read_text())
        tokens = data.get("tokens") if isinstance(data.get("tokens"), dict) else data
        token = tokens.get("access_token") or data.get("access_token")
        account = tokens.get("account_id") or data.get("account_id")
        for name, value, limit in [("Token", token, 2048), ("Account ID", account, 128)]:
            if not isinstance(value, str) or not value or len(value) > limit or any(ord(c) <= 32 or ord(c) > 126 for c in value):
                raise ValueError(f"Invalid {name}; sign in to Codex with ChatGPT first")
        content = '#pragma once\n// Local credentials; do not commit or distribute this firmware.\n'
        content += '#define CODEX_INITIAL_TOKEN ' + json.dumps(token) + '\n'
        content += '#define CODEX_INITIAL_ACCOUNT ' + json.dumps(account) + '\n'
        # Restrict permissions before opening an existing destination too.
        if args.output.is_symlink():
            raise ValueError("Output must not be a symbolic link")
        fd = os.open(args.output, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
        with os.fdopen(fd, "w") as output:
            os.fchmod(output.fileno(), 0o600)
            output.write(content)
        print(f"Wrote {args.output}; credentials were not printed")
    except (OSError, ValueError, TypeError, AttributeError):
        parser.exit(1, "Could not import Codex credentials; check the auth file and ChatGPT login.\n")


if __name__ == "__main__":
    main()
