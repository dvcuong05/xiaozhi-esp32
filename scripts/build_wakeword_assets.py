#!/usr/bin/env python3
"""Build one N16R8 assets image for every ESP-SR WakeNet model for ESP32-S3."""

from __future__ import annotations

import argparse
import hashlib
import json
import sys
from pathlib import Path

import build_default_assets as assets_builder
from build import _collect_wake_words


ROOT = Path(__file__).resolve().parents[1]
MODEL_ROOT = ROOT / "managed_components" / "espressif__esp-sr" / "model"
DEFAULT_BASE = ROOT / "build" / "generated_assets.bin"
FLASH_ARGS = ROOT / "build" / "flasher_args.json"
ASSETS_OFFSET = 0x800000
ASSETS_LIMIT = 8 * 1024 * 1024


def build_catalog(base_assets: Path, output_dir: Path) -> dict[str, object]:
    if not base_assets.is_file():
        raise FileNotFoundError(f"Base assets image not found: {base_assets}")
    flash_args = json.loads(FLASH_ARGS.read_text(encoding="utf-8"))
    flash_settings = flash_args.get("flash_settings", {})
    if flash_settings.get("flash_size") != "16MB":
        raise ValueError("Build metadata must identify a 16 MB N16R8 flash")

    output_dir.mkdir(parents=True, exist_ok=True)
    models: list[dict[str, object]] = []
    for item in _collect_wake_words():
        targets = item.get("targets", [])
        if "esp32s3" not in targets:
            continue

        model_id = str(item["model"])
        model_paths = assets_builder.get_wakenet_model_paths([model_id], str(MODEL_ROOT))
        if len(model_paths) != 1:
            raise FileNotFoundError(f"ESP-SR model directory missing for {model_id}")

        output_path = output_dir / f"{model_id}.bin"
        assets_builder.configure_assets_models(
            str(base_assets),
            str(output_path),
            model_paths,
            [],
            idf_target="esp32s3",
            max_size=ASSETS_LIMIT,
        )
        payload = output_path.read_bytes()
        models.append(
            {
                "id": model_id,
                "phrase": str(item["phrase"]),
                "file": output_path.name,
                "size": len(payload),
                "sha256": hashlib.sha256(payload).hexdigest(),
            }
        )

    if not models:
        raise RuntimeError("No ESP32-S3 WakeNet models were found")

    canonical = json.dumps(models, ensure_ascii=False, sort_keys=True, separators=(",", ":"))
    release_id = hashlib.sha256(canonical.encode("utf-8")).hexdigest()[:16]
    manifest = {
        "schema_version": 1,
        "release_id": release_id,
        "board": "kynangso-robot-n16r8",
        "chip": "esp32s3",
        "assets_offset": ASSETS_OFFSET,
        "assets_partition_size": ASSETS_LIMIT,
        "flash_mode": flash_settings.get("flash_mode"),
        "flash_freq": flash_settings.get("flash_freq"),
        "flash_size": flash_settings["flash_size"],
        "models": models,
    }
    manifest_path = output_dir / "manifest.json"
    manifest_path.write_text(
        json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
    )
    return manifest


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--base-assets", type=Path, default=DEFAULT_BASE)
    parser.add_argument("--output-dir", type=Path, required=True)
    args = parser.parse_args()
    try:
        manifest = build_catalog(args.base_assets.resolve(), args.output_dir.resolve())
    except (OSError, RuntimeError, ValueError) as error:
        print(f"[ERROR] {error}", file=sys.stderr)
        return 1
    print(
        f"Built {len(manifest['models'])} ESP32-S3 wake-word assets; "
        f"release {manifest['release_id']} at {args.output_dir.resolve()}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
