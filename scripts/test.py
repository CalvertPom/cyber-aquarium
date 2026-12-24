#!/usr/bin/env python3
"""Static consistency checks for the CyberAquarium repository."""
from pathlib import Path
import json
import re

root = Path(__file__).resolve().parents[1]
cfg = (root / "aquarium" / "config.h").read_text(encoding="utf-8")
ino = (root / "aquarium" / "aquarium.ino").read_text(encoding="utf-8")
gfx = (root / "aquarium" / "graphics.h").read_text(encoding="utf-8")
spr = (root / "aquarium" / "sprite.h").read_text(encoding="utf-8")
web = (root / "aquarium" / "web.h").read_text(encoding="utf-8")
readme = (root / "README.md").read_text(encoding="utf-8")
flashing = (root / "FLASHING.md").read_text(encoding="utf-8")
guide = (root / "docs" / "从买到玩.html").read_text(encoding="utf-8")
index = (root / "docs" / "index.html").read_text(encoding="utf-8")
manifest = json.loads((root / "docs" / "manifest.json").read_text(encoding="utf-8"))

errors = []


def check(cond, msg):
    if not cond:
        errors.append(msg)


check((root / "aquarium" / "aquarium.ino").exists(), "Arduino sketch main file must match folder name (aquarium/aquarium.ino)")
PIN_MAP = {
    "TFT_SCLK": 12, "TFT_MOSI": 11, "TFT_RST": 8,
    "TFT_DC": 9, "TFT_CS": 10,
}
for name, value in PIN_MAP.items():
    check(re.search(r"#define\s+" + name + r"\s+" + str(value) + r"\b", cfg), f"config.h pin mismatch: {name}")
for pin in (12, 11, 8, 9, 10):
    check(f"GPIO{pin}" in readme, f"README missing GPIO{pin}")
for token in ("FrameCanvas", "writePixels", "buildBackground", "drawHud", "drawBubbles", "drawPelletFx"):
    check(token in ino + gfx, f"Missing implementation token: {token}")
for token in ("buildKoiSprites", "buildBettaSprites", "buildGobySprites", "buildJellySprites",
               "buildClownSprites", "buildChromiSprites", "buildAnemoneSprites", "buildCoralSprites",
               "blitSprite", "drawGlow", "drawJellySprite", "drawSwaySprite", "BETTA_SPR_FLARE"):
    check(token in spr + cfg, f"Missing sprite token: {token}")
check("memcpy(g.buf + CAUS_Y0 * TFT_W, bgBuf + CAUS_Y0 * TFT_W" in gfx,
      "drawCaustics must restore clean bgBuf band before compositing (else caustics accumulate into a bright band)")
for token in ("TH_FRESH", "TH_DEEP", "TH_REEF", "themeForSpecies", "setTheme", "buildSurfacePhases"):
    check(token in gfx + cfg + ino, f"Missing theme token: {token}")
NAMES = ("白蝴蝶鲤", "泰国斗鱼", "黄金虾虎", "夜光水母", "小丑鱼与珊瑚礁", "叶羊海蛞蝓")
for name in NAMES:
    for label, text in (("aquarium.ino", ino), ("web.h", web), ("README.md", readme), ("从买到玩.html", guide)):
        check(name in text, f"{label} missing species: {name}")
for key in ("feed_jelly", "feed_reef", "feed_nudi", "tease_jelly", "tease_reef", "tease_nudi"):
    check(key in ino and key in web, f"Missing action key: {key}")
check("SPECIES_COUNT = 6" in cfg, "Species count must be 6")
check("品种小百科" in web and "小知识" in web, "Web page missing species science cards")
check("Costasiella kuroshimae" in web and "小绵羊海蛞蝓" in web and "盗食质体" in web, "Web page missing nudibranch science card")
check("interactionBurst" in ino and "fxToastUntil" in gfx, "Missing interaction feedback layer")
check("NUDI_CRAWL_Y" in cfg and "buildNudiSprites" in spr and "drawNudiSprite" in spr, "Missing nudibranch species implementation")
for token in ("KOI_MINX       40.0f", "BETTA_MAXX    206.0f", "JELLY_MAXX    216.0f", "CLOWN_MAXX     214.0f", "REEF_EX_RX      90.0f"):
    check(token in cfg, f"Roam range not updated: {token}")
for stale in ("SP_CLOWN", "feed_clown", "tease_clown", "双小丑鱼", "珊瑚微粒"):
    check(stale not in ino + cfg + gfx + spr + web + readme + guide, f"Stale six-option token: {stale}")
for stale in ("三张鱼卡", "五种选择", "五张鱼卡", "五种选择各带", "末行两张居中", "2.46MB", "2.38MB"):
    check(stale not in readme + flashing + guide + web + index, f"Stale wording: {stale}")
check('tag_name: v' + manifest["version"] in (root / ".github" / "workflows" / "build.yml").read_text(encoding="utf-8"),
      "Release tag must match manifest version")
for endpoint in ('"/a"', '"/s"'):
    check(endpoint in ino, f"Missing web endpoint: {endpoint}")
check('AP_SSID "CyberAquarium"' in cfg, "Wrong AP SSID")
check("192.168.4.1" in web and "192.168.4.1" in flashing, "Missing AP URL")
check(manifest["builds"][0]["chipFamily"] == "ESP32-S3", "Wrong chipFamily")
check([p["offset"] for p in manifest["builds"][0]["parts"]] == [0, 32768, 57344, 65536], "Wrong flash offsets")
check(all((root / "docs" / "images" / n).exists() for n in ("ui-overview.png", "web-ui.png", "screen-scene.png", "species.png")),
      "Missing UI images in docs/images")
check("docs/images/ui-overview.png" in readme, "README missing interface screenshot")
check("docs/images/species.png" in readme, "README missing species screenshot")
check("images/ui-overview.png" in (root / "docs" / "从买到玩.html").read_text(encoding="utf-8"),
      "Guide HTML missing interface screenshot")
check("images/species.png" in (root / "docs" / "从买到玩.html").read_text(encoding="utf-8"),
      "Guide HTML missing species screenshot")
sums = root / "docs" / "firmware" / "SHA256SUMS"
if sums.exists():
    names = [line.split()[1] for line in sums.read_text(encoding="utf-8").splitlines() if line.strip()]
    check(set(names) == {"bootloader.bin", "partitions.bin", "boot_app0.bin", "aquarium.bin"}, "SHA256SUMS entries mismatch")

if errors:
    for e in errors:
        print("FAIL:", e)
    raise SystemExit(1)
print("OK: pin map, endpoints, features, images, manifest and docs are consistent")
