# Amulets & Armor Texture Preview

A standalone browser tool for previewing the project's generated PBR texture sets. It reads directly from `Content/HighResTextures` and does not change Unreal assets or runtime code.

## Start

Double-click `RunTexturePreview.bat`. It regenerates `texture-manifest.json`, starts a local server bound to `127.0.0.1:8765`, and opens the preview page. The page loads Three.js 0.180.0 and its OrbitControls/RoundedBoxGeometry add-ons from jsDelivr, so the browser needs network access for those library files. The actual project textures are served locally.

If the browser does not open, visit `http://127.0.0.1:8765/tools/texture-preview/` after starting the batch file. Close the minimized server window to stop the local server.

## Controls

- Search or choose any texture set.
- Choose a sphere, rounded box, cylinder, or torus.
- Adjust repeat count, normal strength, and height displacement.
- Toggle Normal, Roughness, Metalness, and Height maps to compare their effect. BaseColor stays enabled.
- Adjust the warm key, cool fill, neutral rim, and sky-reflection intensity.
- Drag to orbit, use the wheel to zoom, and right-drag to pan.

The effective PBR set is BaseColor, Normal, Roughness, Metalness, and Height. The `_Texture.png` file is the byte-identical BaseColor compatibility copy, so the preview loads BaseColor once rather than applying the same image twice.

After adding more `T_*_BaseColor.png` sets, rerun the launcher or run `py -3 tools/texture-preview/build_texture_manifest.py` to refresh the browser list.
