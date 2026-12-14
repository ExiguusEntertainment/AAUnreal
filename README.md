# Amulets & Armor - Unreal Engine Port

This repository is an in-progress port of the 1997 role-playing game **Amulets & Armor** to Unreal Engine 5.6. It brings the original campaign, game rules, and assets into a native Unreal project while rebuilding the player experience and runtime systems for Windows.

The port is playable in development builds. Complete campaign verification now covers Priest and Paladin routes; broader class coverage, map and presentation gaps, and release validation remain ongoing work.

## Project status

- All 30 campaign maps have imported native level geometry. The current audit also records 1,942 authored inventory placements bound to game objects.
- Working and verified slices cover movement, combat, spells, creatures, equipment, inventory and item use, authored doors and lifts, quest rewards, banking, and saved checkpoints. Coverage varies by feature and map; see the plan for the exact checks and open issues.
- Music is available across all 30 maps, with source audio playing on verified routes. HUD, ambient and scripted audio, lighting, and visual parity still need review along the full campaign.
- All seven quests across all 30 maps have passed fresh-profile automated playthroughs for [Priest](ReviewArtifacts/Loop13-Fresh-20261211-18/ArchiveVerification.json) and [Paladin](ReviewArtifacts/Loop13-Paladin-Full-20261214-12/README.md), each followed by an independent same-build final-save reload. The archives identify their exact source/build versions. These Development-package checks do not replace visual review or Shipping-installer validation.
- Multiplayer is part of the overall goal. It is planned, and player-specific progression and shared world state should be considered as systems evolve.

The roadmap and current completion evidence live in [`PLAN.md`](PLAN.md) and [`LOG.md`](LOG.md). The plan is organized around playable loops, with remaining feature gaps and outside reviews listed there.

## Run the project

Windows preview installers are published under [GitHub Releases](https://github.com/ExiguusEntertainment/AAUnreal/releases).
To build the v0.02 Shipping installer on the development machine, run
`powershell -File tools/release/BuildWindowsRelease.ps1 -Version 0.02`.
This requires Unreal Engine 5.6 and Inno Setup 6. Output goes to
`Saved/Releases/v0.02/Installer`, with a SHA-256 checksum; the packaged game
also records its source commit in `ReleaseBuild.json`.

The project targets Unreal Engine 5.6 (`UnrealAA.uproject`). Open that file with the Unreal Engine 5.6 launcher or editor to inspect and edit the project.

On the current development machine, double-click [`RunGame.bat`](RunGame.bat) to launch the visible WadTown game window. The launcher starts or reuses the project's local Zen cache and uses project-local shader storage to avoid known machine-specific startup issues. Its engine path currently points to `M:\Games\UE_5.6`; update `scripts/run_game.ps1` if your Engine 5.6 installation is elsewhere.

For a headless original-map load, run `RunHeadlessProbe.bat` with an optional map path, map name, and timeout. `AutoTest.bat` runs the L30 WAD automation group. These scripts also use the current machine's UE 5.6 installation path.

## Repository layout

| Path | Contents |
| --- | --- |
| `UnrealAA.uproject`, `Source/` | Unreal project and game module |
| `Plugins/AmuletsAndArmorPort/Source/AAOriginal/` | Original-map parsing, native level construction, and port gameplay systems |
| `Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/` | Original Amulets & Armor source tree used for reference and parity work |
| `Content/Maps/` | Imported map packages and their generated assets |
| `Content/TestData/` | Original map inputs used by import and review tools |
| `Content/OriginalTextures/` | Backed-up source texture PNGs |
| `Content/HighResTextures/` | High-resolution PBR texture sets, tracked with Git LFS |
| `tools/texture-preview/` | Standalone browser-based PBR material preview |
| `ReviewArtifacts/` | Selected screenshots and review files |
| `PLAN.md`, `LOG.md` | Port roadmap and chronological progress record |

## Texture library

The optional high-resolution library currently contains 176 texture sets at 1024x1024. Each set includes BaseColor, Normal, Roughness, Metalness, Height, and a `_Texture` compatibility copy of BaseColor. These PNGs are not yet imported as Unreal assets or connected to a runtime comparison toggle.

Run [`tools/texture-preview/RunTexturePreview.bat`](tools/texture-preview/RunTexturePreview.bat) to browse the materials on a sphere, rounded box, cylinder, or torus under three-point lighting, sky reflections, and a tiled floor. The preview loads Three.js 0.180.0 from jsDelivr, so a network connection is needed for the library code. Its controls and setup are documented in [`tools/texture-preview/README.md`](tools/texture-preview/README.md).

## Characters and saves

A fresh Town start opens the original five-slot character roster. Select an empty slot and **Create**, enter a name, choose a class with the arrows, then accept and begin from the original character preview. Each class uses its original starting attributes and equipment. **Alt+N** reopens the roster in Town; optional passwords are local character-file controls.

**F5** saves and **F9** loads the active character's own checkpoint. The first roster copies a compatible older unnamed checkpoint into slot 0 as Adventurer, preserving the original file and earned belongings. Named characters have separate inventory, Bank, journal, notes, quest progress and visited worlds.

## Current controls

- `Tab` toggles mouse-look mode.
- In mouse-look mode, left mouse attacks; right mouse or `Enter` casts a selected spell.
- In cursor mode, `Ctrl` attacks or uses the ready item. Right mouse examines an object when no runes are selected.
- Enter owned runes with the numeric keypad or original rune buttons. Each accepted entry costs 25 mana; casting also pays the spell's cost. A completed sequence remains available for repeated casting. The next rune starts a new sequence; `Backspace` clears all entered runes.
- `Page Up` / `Page Down` scroll the retained messages. The mouse wheel changes inventory pages or scrolls an open form.

These are the current tested control reminders; individual screens and actions can have additional context-sensitive inputs.
