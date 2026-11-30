#!/usr/bin/env python3
"""Write a browser-friendly list of BaseColor maps in Content/HighResTextures."""

import json
from pathlib import Path

TOOL_DIR = Path(__file__).resolve().parent
PROJECT_ROOT = TOOL_DIR.parents[1]
TEXTURE_DIR = PROJECT_ROOT / "Content" / "HighResTextures"
OUTPUT = TOOL_DIR / "texture-manifest.json"


def main() -> None:
    textures = []
    for path in sorted(TEXTURE_DIR.glob("T_*_BaseColor.png"), key=lambda p: p.name.casefold()):
        name = path.name[len("T_") : -len("_BaseColor.png")]
        textures.append({"name": name})

    OUTPUT.write_text(json.dumps({"textures": textures}, indent=2) + "\n", encoding="utf-8")
    print(f"Wrote {len(textures)} textures to {OUTPUT}")


if __name__ == "__main__":
    main()
