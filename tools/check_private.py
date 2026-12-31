#!/usr/bin/env python3
"""Makes sure no private remote ID gets into git.

Searches the staged files and the complete history (contents, file names and
commit messages) for
  - the ID in firmware/include/local_config.h
  - everything listed in .private-ids, one entry per line: six hex digits are a
    remote ID, anything else is searched for as plain text
and refuses file types that contain an ID without showing it, such as radio
recordings and compiled firmware. Both files are ignored by git.

It cannot recognise an ID inside a picture or a compressed file.
Findings name the place, never the ID. Exit code 1 if anything was found.
"""
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CONFIG = ROOT / "firmware" / "include" / "local_config.h"
PRIVATE_LIST = ROOT / ".private-ids"
FORBIDDEN_NAME = re.compile(
    r"\.(cu8|cs8|cs16|cf32|ook|sub|sr|wav|bin|elf|log|zip|gz|7z)$"
    r"|(^|/)\.private-ids$|^firmware/include/local_config\.h$", re.I)


def git(*args, stdin=None):
    return subprocess.run(["git", "-C", str(ROOT), *args], input=stdin,
                          check=True, capture_output=True).stdout


def reversed_bits(byte):
    return int(f"{byte:08b}"[::-1], 2)


def id_patterns(remote_id):
    """All usual ways to write three bytes, as one regular expression."""
    separator = rb"[^0-9a-zA-Z]{0,8}"
    patterns = []
    # first or last byte first, most or least significant bit first
    for data in (remote_id, bytes(map(reversed_bits, remote_id))):
        for order in (data, data[::-1]):
            patterns.append(re.escape(order))  # raw bytes
            patterns.append(separator.join(b"(?:0x)?%02x" % b for b in order))
            patterns.append(rb"(?<!\d)" + rb"[^0-9a-zA-Z]{1,8}".join(b"0*%d" % b for b in order)
                            + rb"(?!\d)")
            patterns.append(rb"[\s_,]*".join(b"(?:0b)?" + f"{b:08b}".encode() for b in order))
            patterns.append(rb"(?<!\d)%d(?!\d)" % int.from_bytes(order, "big"))
    return re.compile(b"|".join(b"(?:" + p + b")" for p in patterns), re.I)


def load_searches():
    """List of (description without the secret, regular expression)."""
    searches = []
    if CONFIG.exists():
        match = re.search(r"REMOTE_ID\[3\]\s*=\s*\{([^}]*)\}", CONFIG.read_text())
        if not match:
            sys.exit(f"cannot find REMOTE_ID in {CONFIG}")
        remote_id = bytes(int(x, 0) for x in match[1].split(","))
        searches.append(("ID from local_config.h", id_patterns(remote_id)))
    if PRIVATE_LIST.exists():
        for number, line in enumerate(PRIVATE_LIST.read_text().splitlines(), 1):
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            if re.fullmatch("[0-9a-fA-F]{6}", line):
                pattern = id_patterns(bytes.fromhex(line))
            else:
                pattern = re.compile(re.escape(line.encode()), re.I)
            searches.append((f"entry in line {number} of .private-ids", pattern))
    return searches


def objects_to_check():
    """Yields (place, content) for staged files, history, commits and tags."""
    names = {}
    for entry in git("ls-files", "-s", "-z").split(b"\0"):
        if entry:
            info, path = entry.split(b"\t", 1)
            names.setdefault(info.split()[1], set()).add(path.decode(errors="replace"))
    for line in git("rev-list", "--objects", "--all").splitlines():
        sha, _, path = line.partition(b" ")
        names.setdefault(sha, set()).add(path.decode(errors="replace"))

    output = git("cat-file", "--batch", stdin=b"\n".join(names) + b"\n") if names else b""
    position = 0
    while position < len(output):
        end = output.index(b"\n", position)
        sha, kind, size = output[position:end].split()
        content = output[end + 1:end + 1 + int(size)]
        position = end + 1 + int(size) + 1
        if kind == b"tree":
            continue  # only lists names, which are checked anyway
        for name in names[sha]:
            yield name or f"{kind.decode()} {sha[:10].decode()}", content


def main():
    searches = load_searches()
    problems = set()
    count = 0
    for place, content in objects_to_check():
        count += 1
        if FORBIDDEN_NAME.search(place):
            problems.add(f"{place}: this kind of file must not be published")
        for description, pattern in searches:
            if pattern.search(content):
                problems.add(f"{place}: contains the {description}")
            if pattern.search(place.encode()):
                problems.add(f"a file name contains the {description}")
    for problem in sorted(problems):
        print("PRIVATE DATA:", problem, file=sys.stderr)
    if problems:
        sys.exit(1)
    print(f"no private data found: {count} files and commits, {len(searches)} private entries")
    if not searches:
        print("note: no local_config.h and no .private-ids here, so only file types were checked")


if __name__ == "__main__":
    main()
