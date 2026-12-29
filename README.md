# Amulets & Armor - Unreal Engine Port

This repository is an in-progress port of the 1997 role-playing game **Amulets & Armor** to Unreal Engine 5.6. It brings the original campaign, game rules, and assets into a native Unreal project while rebuilding the player experience and runtime systems for Windows.

The Windows v0.04 preview candidate passed automated single-player campaigns for the Priest and Paladin. The classic interface changes described below are on main and postdate the tagged v0.04 build. They still need a new Shipping build and hands-on gameplay, audio and installer review.

## Project status

- All 30 campaign maps have imported native level geometry. The current audit also records 1,942 authored inventory placements bound to game objects.
- Working and verified slices cover movement, combat, spells, creatures, equipment, inventory and item use, authored doors and lifts, quest rewards, banking, and saved checkpoints. Coverage varies by feature and map; see the plan for the exact checks and open issues.
- Music is available across all 30 maps, with source audio playing on verified routes. HUD, ambient and scripted audio, lighting, and visual parity still need review along the full campaign.
- On [v0.04 RC33](docs/verification/2026-12-27-RC33.md), a Priest and a Paladin each completed all seven quests and 30 maps from separate empty profiles on the same Shipping build. Each final save passed a cold restart. An isolated installer test also verified Mage creation, saving, restarting and uninstalling.
- This branch adds experimental [cooperative play](docs/CooperativePlay.md) for a player-hosted game on a trusted LAN. Use the same Networking build on each machine. The v0.04 installer predates multiplayer.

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

## Play together

To try both sides on this development PC, run [RunLocalCoop.bat](RunLocalCoop.bat). It opens two game windows with separate profiles under `Saved/LocalCoop`. Host on the left and join `127.0.0.1` on the right. Only the left window plays audio. This launcher is restricted to loopback. For separate development PCs, run [RunLanCoop.bat](RunLanCoop.bat) on each machine. The console shows the checkout revision and private IPv4 addresses. Use the host's Wi-Fi or Ethernet address for your shared network. See the [two-person playtest](docs/CooperativePlay.md#two-person-playtest).

1. At the character selection screen choose **Host** with Alt+H. Enter a name, select a class and confirm. Return to the same host name to resume a party save.
2. On another computer choose **Join** with Alt+J. Enter a different name, choose a class and use Tab to enter the host's LAN IPv4 address. The default port is UDP 7777.
3. The host starts an adventure at Town Hall. The party travels together when a player takes an exit. Type `/party` in COM to check who is connected.
4. The host can save on safe ground with F5. Use Alt+N in Town or Escape in a dungeon to leave. Keep the original guest profile and use the same address and character name when reconnecting.

For two **Epic** players on one PC, [RunOnlineCoopPair.bat](RunOnlineCoopPair.bat) opens Host and Guest windows or adds the missing one. Each player needs a different authorized Epic account. See [two-player setup](docs/EpicOnline.md#two-players-on-one-development-pc).

For profile locations, ownership rules, test coverage and limitations see [cooperative play](docs/CooperativePlay.md).

For the optional **Epic Online Services development build**, follow [Epic setup and live testing](docs/EpicOnline.md) before using [RunOnlineCoop.bat](RunOnlineCoop.bat). The host advertises a four-player game and guests can browse by hero name. This path requires a private Epic product and a separate live test. The standard launchers keep using direct connections.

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

On a fresh standalone launch, the title is followed by the illustrated Exiguus story card. Press a key or left-click to skip the intro and open the five-slot character roster. Select an empty slot and **Create**, enter a name, choose a class with the arrows, then accept and begin from the character preview. New characters start with the help journal open on the right. Use the arrows below the page to read the introduction and the spells for your class. **Alt+N** reopens the roster in Town. Optional passwords are local character-file controls.

**F5** saves and **F9** loads the active character's own checkpoint. The first roster copies a compatible older unnamed checkpoint into slot 0 as Adventurer, preserving the original file and earned belongings. Named characters have separate inventory, Bank, journal, notes, quest progress and visited worlds.

## Current controls

- `Tab` toggles mouse-look mode.
- In mouse-look mode, left mouse attacks; right mouse or `Enter` casts a selected spell.
- In cursor mode, `Ctrl` attacks or uses the ready item. Hold right mouse to show the eye cursor, then release over an item to inspect it. This also works on merchant stock.
- In a dungeon, `Alt` + left-click a world pickup with an empty hand to equip it if a suitable slot is free. Otherwise the game tries to store it. `Left Shift` + left-click goes straight to storage.
- In the bag, drop a held item over a single other item to swap them. Compatible items stack first. A drop spanning multiple items leaves everything in place.
- In the Store or Bank, `Shift` + left-click a bag item with an empty hand to sell it if the merchant accepts it. Check the tan message bar for the result.
- In Town, the lower buttons change the right panel without leaving the current service. Use the rune buttons and Cast for character spells such as Rejuvenate. Projectiles and movement spells that need a 3D view require a dungeon.
- The Town Hall X saves your active named character and returns to character selection. The Inn, Store and Bank X returns to Town Hall.
- At the Bank, the left arrow deposits all carried coins of that denomination. The right arrow withdraws one coin and makes change from a larger balance when needed.
- Open COM with the center menu button or Alt + keypad 5. Select a line and press Say or Enter to hear your class's voice. Typed messages are shown locally in single player.
- Drag the scrollbar thumb to move through long text, or click above or below it to page.
- Enter owned runes with the numeric keypad or original rune buttons. Each accepted entry costs 25 mana; casting also pays the spell's cost. A completed sequence remains available for repeated casting. The next rune starts a new sequence; `Backspace` clears all entered runes.
- `Page Up` / `Page Down` scroll the retained messages. The mouse wheel changes inventory pages or scrolls an open form.

These are the current tested control reminders; individual screens and actions can have additional context-sensitive inputs.
