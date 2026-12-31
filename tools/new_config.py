#!/usr/bin/env python3
"""Creates firmware/include/local_config.h with a random remote ID.

Refuses to overwrite an existing file: a new ID has to be registered with the
heater again. The ID is not printed, because it is private.
"""
import re
import secrets
import sys
from pathlib import Path

INCLUDE = Path(__file__).resolve().parent.parent / "firmware" / "include"


def main():
    target = INCLUDE / "local_config.h"
    template = (INCLUDE / "local_config.example.h").read_text()

    remote_id = bytes(3)
    while remote_id in (bytes(3), b"\xff" * 3):
        remote_id = secrets.token_bytes(3)
    code = ", ".join(f"0x{b:02x}" for b in remote_id)

    # drop the instructions at the top of the example, then fill in the ID
    body = template[template.index("#pragma once"):]
    body, count = re.subn(r"\{0x00, 0x00, 0x00\}", "{" + code + "}", body)
    assert count == 1, "local_config.example.h has changed"

    try:
        with open(target, "x") as f:
            f.write("// PRIVATE: contains the remote ID. Never publish this file.\n" + body)
    except FileExistsError:
        sys.exit(f"{target} already exists, nothing changed")
    target.chmod(0o600)
    print(f"wrote {target}")


if __name__ == "__main__":
    main()
