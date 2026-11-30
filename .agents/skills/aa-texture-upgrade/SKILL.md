---
name: aa-texture-upgrade
description: Upgrade Amulets & Armor surface textures into consistent, high-resolution, seamlessly repeating PBR maps for Unreal. Use when creating or revising the project's HighResTextures assets.
---

# Amulets & Armor texture upgrade

Create a visibly higher-detail reinterpretation of each original surface texture, then derive PBR maps from it. Preserve the source PNGs and the existing game textures. A larger file made only by resampling is not an upgrade.

## Project locations

- Original PNG backup: `Content/OriginalTextures/`
- Generated maps: flat in `Content/HighResTextures/` (no level or texture subfolders)
- Use filenames `T_<TEXTURE>_BaseColor.png`, `T_<TEXTURE>_Normal.png`, `T_<TEXTURE>_Roughness.png`, `T_<TEXTURE>_Metalness.png`, and `T_<TEXTURE>_Height.png`. Keep `T_<TEXTURE>_Texture.png` as a byte-identical BaseColor compatibility copy when following the existing library convention.
- Record batch progress, unresolved source names, and failed maps in `LOG.md`.

## Conversion workflow

1. Match each requested Unreal texture name to its original PNG. Check the source dimensions and whether the asset is a surface meant to tile. Do not alter source files. Reuse an existing generated set when the same source texture is already represented in the flat library; resolve filename collisions by comparing content before replacing anything.
2. Use the connected 3D AI Studio MCP to reinterpret the original image at square 1024×1024 resolution. Use an image-edit operation with the original as reference, a 1:1 aspect ratio, and 1K output. Prompt explicitly for a seamless, repeating tile on both axes. Do not use a plain resize as a substitute for AI detail reconstruction.

   Prompt template:

   > Reinterpret this source texture as a detailed higher-resolution version of the same surface, preserving its recognizable material, colors, and motif. Make it a seamless, tileable repeating texture on both horizontal and vertical axes, with all four edges matching cleanly. Output exactly 1024×1024 pixels. No lighting gradients, cast shadows, perspective, borders, or added objects.

3. Check the generated image's actual dimensions before continuing. Confirm that opposite edges repeat cleanly by previewing a 3×3 tile when possible. If the output is not 1024×1024 or has visible seams, revise or regenerate it; do not label it high resolution or accept it based only on the prompt.
4. Pass the accepted 1024×1024 reinterpretation to the MCP image-to-material operation to create BaseColor, Normal, Roughness, Metalness, and Height maps. This operation produces seamless maps but has no prompt or resolution parameter, so its result must be checked rather than assumed to be 1024×1024.
5. Download the maps as PNGs to the flat `Content/HighResTextures/` directory. Verify every map's dimensions and file size. Store the base texture as BaseColor and, if preserving the current naming convention, create the `_Texture.png` alias as an exact copy of BaseColor.
6. Review a small representative sample visually for material identity, useful surface detail, correct tiling, and sensible PBR maps before processing a large batch. Preserve original transparency only when it is part of the source's intended surface behavior.
7. If the MCP reports insufficient credits, stop new generations, finish downloading already-completed results, and log exactly what is complete, partial, failed, or still pending. Do not silently substitute low-resolution outputs or overwrite originals.

## Completion checks

- Every accepted reinterpretation and every resulting PBR map is 1024×1024.
- BaseColor and all PBR maps tile cleanly horizontally and vertically.
- Filenames are unique in the flat folder; identical cross-map assets are deduplicated, and conflicting files are reported instead of overwritten.
- Original PNG backup and original game textures remain unchanged.
- `LOG.md` reports completed and unresolved texture names and notes any MCP limitation.
