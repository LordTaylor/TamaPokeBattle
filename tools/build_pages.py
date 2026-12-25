"""Stage only the public World installer and its five firmware parts."""
import argparse
import hashlib
import json
import re
from pathlib import Path
import shutil

parser = argparse.ArgumentParser()
parser.add_argument("output", type=Path)
out = parser.parse_args().output
root = Path(__file__).resolve().parents[1]
web = root / "web"
manifest = web / "manifest-world.json"
data = json.loads(manifest.read_text())
version = data["version"]
build, = data["builds"]
parts = build["parts"]
if build["chipFamily"] != "ESP32-S3" or [p["offset"] for p in parts] != [0, 32768, 57344, 65536, 7405568]:
    raise SystemExit("Unexpected board or flash layout")
if out.exists() and any(out.iterdir()):
    raise SystemExit("Choose an empty output directory")
(out / "firmware").mkdir(parents=True, exist_ok=True)
for part, suffix, limit in zip(parts, ["bootloader", "partitions", "boot_app0", "app", "graphics"],
                               [32768, 4096, 8192, 3145728, 4194304]):
    path = part["path"]
    if path != f"firmware/tamapoke-{version}-{suffix}.bin" or Path(path).parent != Path("firmware"):
        raise SystemExit("Invalid image path")
    image = (web / path).read_bytes()
    if not 0 < len(image) <= limit or (suffix == "app" and version.encode() not in image):
        raise SystemExit(f"Invalid image: {path}")
    (out / path).write_bytes(image)
shutil.copyfile(manifest, out / manifest.name)
shutil.copyfile(root / "docs/pocket/pocket-screens.png", out / "screens.png")
shutil.copyfile(root / "docs/pocket/east-blue.png", out / "east-blue.png")
shutil.copyfile(root / "docs/pocket/Hearts.png", out / "hearts.png")
shutil.copyfile(root / "docs/pocket/Chess.png", out / "chess.png")
shutil.copyfile(root / "docs/pocket/Chess-two.png", out / "chess-two.png")
# one hash for all scripts: a browser never mixes an old one with a new one
scripts = {name: (web / "pages" / name).read_text() for name in ("backup.js", "update.js", "backup-ui.js")}
stamp = hashlib.sha256("".join(scripts.values()).encode()).hexdigest()[:12]
for name, imports in {"update.js": ["backup.js"], "backup-ui.js": ["backup.js", "update.js"]}.items():
    for used in imports:
        if scripts[name].count(f"'./{used}'") != 1:
            raise SystemExit(f"{name} must import {used} once")
        scripts[name] = scripts[name].replace(f"'./{used}'", f"'./{used}?v={stamp}'")
for name, text in scripts.items():
    (out / name).write_text(text)
html = (web / "pages/index.html").read_text()
html = html.replace("{{HASH}}", stamp).replace("{{VERSION}}", version).replace("{{NUMBER}}", version.split("-")[0])
# Reject stale links even when the displayed version and firmware agree.
for page in (html, (web / "world.html").read_text(), (root / "README.md").read_text()):
    tags = re.findall(r"/releases/(?:tag|download)/v([\w.-]+)", page)
    if not tags or set(tags) != {version}:
        raise SystemExit(f"Release links {tags} do not match {version}")
(out / "index.html").write_text(html)
