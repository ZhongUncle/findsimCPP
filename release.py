"""Version checks and installation for findsim on macOS."""

import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

VERSION = Path("VERSION")
ATTR = "local.src.release"
# Known 1.0.0 binary from before the installer wrote version attributes.
LEGACY = "e3cd6b76225a79811b1d3104c041e12b3bd69263dfc2ca02b1168000c17ee174"


def number(value):
    if not re.fullmatch(r"[0-9]+(?:\.[0-9]+){0,2}", value):
        raise ValueError("Invalid version")
    return tuple(map(int, (value.split(".") + ["0", "0"])[:3]))


def show(version):
    return ".".join(map(str, version))


def bump(current):
    part = os.environ.get("PART", "patch")
    choices = ("major", "minor", "patch")
    if part not in choices:
        raise ValueError("PART must be major, minor or patch")
    index = choices.index(part)
    parts = list(current)
    parts[index] += 1
    parts[index + 1:] = [0] * (2 - index)
    VERSION.write_text(show(parts) + "\n")
    print(f"findsim {show(current)} -> {show(parts)} (not installed)")


def checksum(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def installed_version(dest):
    if dest.is_symlink() or (dest.exists() and not dest.is_file()):
        raise ValueError("Installation target must be a regular file")
    if not dest.exists():
        return None
    digest = checksum(dest)
    tag = subprocess.run(["xattr", "-p", ATTR, dest], capture_output=True, text=True)
    if tag.returncode == 0:
        tool, version, expected = tag.stdout.strip().split(":")
        if tool == "findsim" and expected == digest:
            return number(version)
    elif digest == LEGACY:
        return (1, 0, 0)
    raise ValueError("Cannot verify existing findsim. File left unchanged.")


def install(current, apply):
    dest = Path(os.environ["BINDIR"]).absolute() / "findsim"
    if dest.resolve() == Path.cwd() / "findsim":
        raise ValueError("Choose an installation directory outside the build directory")
    old = installed_version(dest)
    if old is None:
        state = "new install"
    elif old < current:
        state = "upgrade"
    elif old == current:
        state = "same version, skipping"
    else:
        state = "newer version installed, skipping"
    print(f"findsim {show(old) if old else 'missing'} -> {show(current)} ({state})", flush=True)
    if not apply or (old is not None and old >= current):
        return

    subprocess.run(["make", "-B", "findsim"], check=True)
    dest.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=Path.cwd() / "tmp") as folder:
        staged = Path(folder) / "findsim"
        shutil.copy("findsim", staged)
        staged.chmod(0o755)
        tag = f"findsim:{show(current)}:{checksum(staged)}"
        subprocess.run(["xattr", "-w", ATTR, tag, staged], check=True)
        if installed_version(dest) != old:
            raise ValueError("Installation target changed during build")
        os.replace(staged, dest)


if __name__ == "__main__":
    try:
        action, = sys.argv[1:]
        current = number(VERSION.read_text().strip())
        if action == "bump":
            bump(current)
        elif action in ("install", "install-status"):
            install(current, action == "install")
        else:
            raise ValueError("Unknown action")
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as exc:
        sys.exit(f"findsim release failed: {exc}")
