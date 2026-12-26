"""Check exactly the staged tree. Never print suspect content."""
import os
import re
import subprocess
import sys
from pathlib import Path


def git(*args):
    return subprocess.check_output(["git", *args])


def check():
    entries = {}
    for entry in git("ls-files", "--stage", "-z").split(b"\0"):
        if not entry:
            continue
        head, path = entry.split(b"\t", 1)
        mode, oid, stage = head.split()
        if mode not in {b"100644", b"100755"} or stage != b"0":
            raise ValueError("Unexpected mode or unresolved entry")
        entries[os.fsdecode(path)] = oid
    policy = git("show", ":.gitignore").decode()
    expected = {line[2:] for line in policy.splitlines()
                if line.startswith("!/") and not line.endswith("/")}
    if set(entries) != expected or not expected:
        raise ValueError("The Git index and explicit source list differ")
    sensitive = re.compile(
        r"(/Us" r"ers/|/Vol" r"umes/|/private/" r"var/|[\w.+-]+@[\w.-]+\.[A-Za-z]{2,}|"
        r"----" r"-BEGIN [A-Z ]*PRIVATE KEY-----|gh[pousr]_[a-zA-Z0-9]{20,}|"
        r"github_pat_[\w]{20,}|AKIA[A-Z0-9]{16}|"
        r"(?i:(?:access_token|refresh_token|password|api[_-]?key|secret)\s*[:=]\s*[^\s]{4,}))"
    )
    total = 0
    for path, oid in entries.items():
        data = git("cat-file", "blob", oid)
        if (len(data) > 128 * 1024 or b"\0" in data
                or sensitive.search(data.decode("utf-8"))):
            raise ValueError("Review staged source file " + path)
        total += len(data)
        if Path(path).is_symlink() or Path(path).read_bytes() != data:
            raise ValueError("Tree differs from index for " + path)
    print(f"Reviewed source paths: {len(entries)} files, {total} bytes")


if __name__ == "__main__":
    try:
        check()
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
