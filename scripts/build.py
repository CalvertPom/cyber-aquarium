#!/usr/bin/env python3
"""Build CyberAquarium firmware with arduino-cli and stage the four flash segments."""
import glob
import hashlib
import os
import shutil
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SKETCH = ROOT / "aquarium"
BUILD = ROOT / "build"
OUT = ROOT / "docs" / "firmware"
# huge_app 让 arduino-cli 的体积检查按大应用放行；实际分区表取自 aquarium/partitions.csv（app0/app1 各 4MB）
FQBN = "esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=huge_app"


def find_boot_app0():
    candidates = []
    for base in (
        os.environ.get("ARDUINO_DIRECTORIES_DATA"),
        str(Path.home() / "AppData" / "Local" / "Arduino15"),
        str(Path.home() / ".arduino15"),
    ):
        if base:
            candidates += glob.glob(
                os.path.join(base, "packages", "esp32", "hardware", "esp32", "*", "tools", "partitions", "boot_app0.bin")
            )
    if not candidates:
        raise SystemExit("boot_app0.bin not found; install esp32 core first")
    return Path(sorted(candidates)[-1])


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    cli = os.environ.get("ARDUINO_CLI", "arduino-cli")
    cmd = [
        cli, "compile", "--fqbn", FQBN,
        "--build-path", str(BUILD),
        "--output-dir", str(BUILD),
        str(SKETCH),
    ]
    libs = os.environ.get("ARDUINO_LIBS")
    if libs:
        cmd += ["--libraries", libs]
    subprocess.run(cmd, check=True)

    def pick(*names):
        for name in names:
            p = BUILD / name
            if p.exists():
                return p
        return BUILD / names[-1]

    segments = {
        "bootloader.bin": pick("aquarium.ino.bootloader.bin", "bootloader.bin"),
        "partitions.bin": pick("aquarium.ino.partitions.bin", "partitions.bin"),
        "boot_app0.bin": find_boot_app0(),
        "aquarium.bin": BUILD / "aquarium.ino.bin",
    }
    OUT.mkdir(parents=True, exist_ok=True)
    for name, src in segments.items():
        if not src.exists():
            raise SystemExit("Missing segment: " + str(src))
        shutil.copy2(src, OUT / name)
    for stale in OUT.glob("*.bin"):
        if stale.name not in segments:
            stale.unlink()

    merged = BUILD / "aquarium.ino.merged.bin"
    if merged.exists():
        shutil.copy2(merged, ROOT / "firmware" / "cyberaquarium-merged-16MB.bin")

    lines = [" ".join((sha256(OUT / name), name)) for name in segments]
    (OUT / "SHA256SUMS").write_text("\n".join(lines) + "\n", encoding="utf-8")
    for name, digest in zip(segments, lines):
        print(digest)
    print("Staged 4 segments + SHA256SUMS in", OUT)


if __name__ == "__main__":
    main()
