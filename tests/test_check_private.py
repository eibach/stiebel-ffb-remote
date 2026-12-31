#!/usr/bin/env python3
"""Checks that tools/check_private.py finds a made-up ID in all its spellings."""
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

CHECKER = Path(__file__).resolve().parent.parent / "tools" / "check_private.py"

LEAKS = {
    "source code": b"{0xC1, 0xd2, 0x0E}",
    "hex": b"id c1d20e",
    "hex dump of a frame": b"01 7c c1 d2 0e 55",
    "colons": b"C1:D2:0E",
    "reversed bytes": b"0e d2 c1",
    "bits as transmitted": b"10000011 01001011 01110000",
    "bits": b"110000011101001000001110",
    "decimal bytes": b"[193, 210, 14]",
    "decimal number": b"id=12702222",
    "raw bytes": b"\0\xc1\xd2\x0e\0",
    "plain text entry": b"serial 555000-1234.",
}


def run(folder, *command):
    return subprocess.run(command, cwd=folder, capture_output=True, text=True)


def new_repository(folder):
    (folder / "tools").mkdir(parents=True)
    shutil.copy(CHECKER, folder / "tools")
    run(folder, "git", "init", "-q")
    run(folder, "git", "config", "user.name", "test")
    run(folder, "git", "config", "user.email", "test@example.com")
    (folder / ".private-ids").write_text("# made up\nc1d20e\n555000-1234\n")
    (folder / "file.txt").write_text("harmless: c1 d2 0f, 193 210 141\n")
    run(folder, "git", "add", "file.txt")
    return folder


def finds_problem(folder):
    result = run(folder, sys.executable, "tools/check_private.py")
    assert "c1d20e" not in (result.stdout + result.stderr).lower(), "checker printed the ID"
    assert "Traceback" not in result.stderr, result.stderr
    return result.returncode != 0


def main():
    failures = 0

    def check(name, ok):
        nonlocal failures
        failures += not ok
        print("ok  " if ok else "FAIL", name)

    with tempfile.TemporaryDirectory() as temp:
        temp = Path(temp)
        repo = new_repository(temp / "clean")
        check("harmless file passes", not finds_problem(repo))

        for number, (name, content) in enumerate(LEAKS.items()):
            repo = new_repository(temp / str(number))
            (repo / "file.txt").write_bytes(content)
            run(repo, "git", "add", "file.txt")
            check(f"finds {name}", finds_problem(repo))

        repo = new_repository(temp / "recording")
        (repo / "a.cu8").write_bytes(b"x")
        run(repo, "git", "add", "-f", "a.cu8")
        check("refuses a recording", finds_problem(repo))

        repo = new_repository(temp / "config")
        (repo / ".private-ids").unlink()
        (repo / "firmware/include").mkdir(parents=True)
        (repo / "firmware/include/local_config.h").write_text(
            "static constexpr uint8_t REMOTE_ID[3] = {0xc1, 0xd2, 0x0e};\n")
        check("local_config.h itself may exist", not finds_problem(repo))
        (repo / "file.txt").write_text("c1d20e")
        run(repo, "git", "add", "file.txt")
        check("finds the ID from local_config.h", finds_problem(repo))

        repo = new_repository(temp / "history")
        (repo / "file.txt").write_text("c1d20e")
        run(repo, "git", "add", "file.txt")
        run(repo, "git", "commit", "-qm", "one")
        (repo / "file.txt").write_text("removed")
        run(repo, "git", "add", "file.txt")
        run(repo, "git", "commit", "-qm", "two")
        check("finds it in old commits", finds_problem(repo))

        repo = new_repository(temp / "message")
        run(repo, "git", "commit", "-qm", "my id is c1d20e")
        check("finds it in a commit message", finds_problem(repo))

    print(f"{failures} failures")
    return failures != 0


if __name__ == "__main__":
    sys.exit(main())
