#!/usr/bin/env python3
"""Build the bundled Survey Jetpack for Sly 3 with SLY_LEGACY_GADGETS=1."""

import argparse
import hashlib
import io
import json
import os
from pathlib import Path
import tempfile
import zipfile


# The classic engine implements this particular sample's flight and presentation.
# Only update this pin after comparing a new release with legacy_gadget.h.
SOURCE_SHA256 = "1c5c08daceca13c27e9799d1d71a8fa5bdf0a6f001471dc454849ad19eee7ef5"


def build(source: Path, output: Path) -> None:
    if output.exists() and source.samefile(output):
        raise ValueError("The classic package needs its own output path")
    with source.open("rb") as stream:
        payload = stream.read(1024 * 1024 + 1)
    if hashlib.sha256(payload).hexdigest() != SOURCE_SHA256:
        raise ValueError("Expected the official universal Outback Survey Jetpack 1.1.0")

    with zipfile.ZipFile(io.BytesIO(payload)) as package:
        manifest = json.loads(package.read("mod.json"))
        # LoadGadgetDefinitions builds the persistent item key from the JSON stem.
        local_id = manifest.pop("runtime")["key"].split(":")[1]
        del manifest["permissions"]
        manifest["format_version"] = 1
        manifest["regions"] = ["Europe v1.00", "Europe", "USA"]
        # The guest's automatic L1 binding in Test World is not part of format 1.
        manifest["description"] = manifest["description"].removesuffix(" In Test World, use L1.")

        base = f"files/Gadgets/Definitions/{manifest['id']}/"
        definition_path = base + local_id + ".json"
        definition = json.loads(package.read(definition_path))
        definition["behavior"] = "jetpack"
        files = {"cover.png": package.read("cover.png")}
        model = definition["attachment"]
        files[base + "Models/" + local_id + ".glb"] = package.read(base + "Models/" + model["file"])
        model["file"] = local_id + ".glb"
        for event in ("start", "stop", "overheat"):
            field = event + "SoundFile"
            filename = f"{local_id}-{event}.wav"
            files[base + "Audio/" + filename] = package.read(base + "Audio/" + definition[field])
            definition[field] = filename

    for path, data in (("mod.json", manifest), (definition_path, definition)):
        files[path] = json.dumps(data, ensure_ascii=False, sort_keys=True, separators=(",", ":")).encode("utf-8")
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=output.parent, delete=False) as temporary:
        path = Path(temporary.name)
    try:
        with zipfile.ZipFile(path, "w") as archive:
            for name in sorted(files):
                entry = zipfile.ZipInfo(name)  # fixed ZIP timestamp, no compression
                entry.create_system = 3
                entry.external_attr = 0o100644 << 16
                archive.writestr(entry, files[name])
        os.replace(path, output)
    finally:
        path.unlink(missing_ok=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, metavar="SOURCE.sly3mod")
    parser.add_argument("output", type=Path, metavar="OUT.sly3mod")
    args = parser.parse_args()
    try:
        build(args.source, args.output)
    except (OSError, ValueError) as error:
        parser.error(str(error))
