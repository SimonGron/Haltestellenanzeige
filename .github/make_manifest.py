import hashlib
import json
import sys
from pathlib import Path

version = sys.argv[1]
site = Path(sys.argv[2])
binary = site / f"{version}.ota.bin"
manifest = {
    "name": "haltestellenanzeige.waveshare",
    "version": version,
    "builds": [{
        "chipFamily": "ESP32-S3",
        "ota": {"path": binary.name, "md5": hashlib.md5(binary.read_bytes()).hexdigest()},
    }],
}
(site / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
