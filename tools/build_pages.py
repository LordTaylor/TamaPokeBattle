"""Stage only the public World installer and its five firmware parts."""
import argparse
import json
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
for script in ("backup.js", "backup-ui.js"):
    shutil.copyfile(web / "pages" / script, out / script)
html = (web / "pages/index.html").read_text()
(out / "index.html").write_text(html.replace("{{VERSION}}", version).replace("{{NUMBER}}", version.split("-")[0]))
