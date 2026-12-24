"""Build and verify one native macOS release archive, isolated from local builds."""

import os
from pathlib import Path
import platform
import re
import shutil
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[2]
TMP = ROOT / "tmp"
VERSION = (ROOT / "VERSION").read_text().strip()
ARCH = platform.machine()


def output(*args):
    return subprocess.check_output(args, text=True).strip()


def package(work):
    webp = Path(output("brew", "--prefix", "webp"))
    decoder = webp / "lib/libwebpdecoder.a"
    for name in ("Makefile", "VERSION", "main.cpp", "stb_image.h"):
        shutil.copyfile(ROOT / name, work / name)
    subprocess.run(["make", "findsim", f"WEBP_PREFIX={webp}", f"WEBP_LIB={decoder}"],
                   cwd=work, check=True)
    exe = work / "findsim"
    subprocess.run(["codesign", "--force", "--sign", "-", exe], check=True)
    if output("lipo", "-archs", exe) != ARCH:
        raise SystemExit("Unexpected binary architecture")
    for line in output("otool", "-L", exe).splitlines()[1:]:
        if not line.strip().startswith(("/usr/lib/", "/System/Library/")):
            raise SystemExit(f"Unexpected runtime dependency: {line}")

    shutil.copyfile(webp / "COPYING", work / "LICENSE-libwebp.txt")
    stb = (ROOT / "stb_image.h").read_text()
    start = stb.index("ALTERNATIVE A - MIT License")
    end = stb.index("ALTERNATIVE B", start)
    (work / "LICENSE-stb.txt").write_text(stb[start:end])
    for name in ("LICENSE", "NOTICE", "CITATION.cff"):
        shutil.copyfile(ROOT / name, work / name)
    archive = work / f"findsim-{VERSION}-macos-{ARCH}.zip"
    subprocess.run(["zip", "-q", archive, "findsim", "LICENSE", "NOTICE", "CITATION.cff",
                    "LICENSE-libwebp.txt",
                    "LICENSE-stb.txt"], cwd=work, check=True)

    unpacked = work / "unpacked"
    subprocess.run(["unzip", "-q", archive, "-d", unpacked], check=True)
    binary = unpacked / "findsim"
    subprocess.run(["codesign", "--verify", binary], check=True)
    if output(binary, "--version").splitlines()[0] != f"findsim {VERSION}":
        raise SystemExit("Unexpected version in ZIP")
    (unpacked / "tmp").mkdir()
    (unpacked / "tests").mkdir()
    shutil.copyfile(ROOT / "tests/test_cli.py", unpacked / "tests/test_cli.py")
    shutil.copyfile(ROOT / "VERSION", unpacked / "VERSION")
    subprocess.run(["python3", "-B", "tests/test_cli.py", "-v"], cwd=unpacked, check=True)

    target = ROOT / "dist"
    target.mkdir(exist_ok=True)
    archive.replace(target / archive.name)
    print(target / archive.name)


if __name__ == "__main__":
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", VERSION) or ARCH not in ("arm64", "x86_64"):
        raise SystemExit("Expected a numeric X.Y.Z version and a supported architecture")
    TMP.mkdir(exist_ok=True)
    os.environ["TMPDIR"] = str(TMP)
    with tempfile.TemporaryDirectory(dir=TMP) as folder:
        package(Path(folder))
