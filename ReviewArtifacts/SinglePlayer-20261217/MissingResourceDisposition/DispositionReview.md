# Missing-original release disposition for v0.04

**Pending human decision.** This document records no exception, installer acceptance or publication approval. RC02 has been built, but its first fresh Shipping campaign failed a verifier checkpoint; final candidate hashes and campaign/installer results belong to the release acceptance report.

The completed **2,077-archive audit** examined 752 unique valid RES/WAD payloads with zero extraction failures. This pass reuses it and reads only the 30 canonical maps, nine known script sound sites and relevant descriptors. No archive scan was repeated, substitute generated, MCP credit spent, asset imported or UE process launched.

For each row, choose whether to retain the documented current fallback/silence/no-op for v0.04, or hold release until a traceable original is supplied. All decisions remain pending in `Manifest.json`. The search covers supplied sources, not every possible archive elsewhere.

## Eight textures

Counts are authored surface slots, not visible pixels or unique polygons. Equal-height neighbors can hide lower/upper bands; later movement can expose them. The JSON includes exact sidedef/sector indices, band names, offsets, linked linedefs and original MAP hashes.

| Resource | Canonical map references (slot count) | Decision |
| --- | --- | --- |
| AASHITTY | L25 (1), L31 (1), L34 (1), L52 (2), L61 (9), L64 (5), L71 (5), L74 (2) | Pending |
| ASHWALL2 | L64 (6) | Pending |
| BLOOD3 | L51 (1) | Pending |
| CEIL3_2 | L74 (4) | Pending |
| FLOOR4_8 | L10 (4), L152 (1), L32 (8), L61 (1), L72 (5) | Pending |
| MARBGRAY | L12 (2), L22 (8), L30 (14), L31 (16), L32 (5), L40 (28), L41 (2), L44 (13), L51 (9), L52 (8), L60 (9), L65 (11), L72 (2) | Pending |
| MARBLE1 | L10 (2), L60 (6), L71 (1), L72 (1) | Pending |
| STARTAN3 | L34 (2) | Pending |

Current behavior is the existing default surface material where an unavailable original is requested. Geometry, wall bands, UV offsets and script behavior remain intact. These are real campaign references, not merely unused texture names. Visibility is state-dependent: the raised-floor area near L30 sector 147 remains a useful MARBGRAY exposure check.

The census expands the older short PLAN list: MARBGRAY also occurs in L12/L72, AASHITTY in L52, MARBLE1 in L10/L71/L72, and FLOOR4_8 in L10/L152/L32. These are additional references to the same eight missing originals.

## Seven sounds

Offsets below are zero-based **script code offsets**; add 64 for the absolute SRP file byte offset. Each opcode 19 and all five typed literals were verified against source bytes again.

| Sound | Authored use | Decision |
| --- | --- | --- |
| 5 | S64.SRP activity 1, offset 68; activity 2, offset 191 | Pending |
| 15 | S153.SRP activity 1, offset 195 | Pending |
| 1508 | S64.SRP activity 1, offset 83; activity 2, offset 206; S65.SRP activity 30, offsets 749 and 776 | Pending |
| 1510 | S64.SRP activity 201, offset 797 | Pending |
| 1514 | S151.SRP activity 1, offset 5 | Pending |
| 1036 | DES00028 crossbow USE local-sound record; SOUND_LATCH | Pending |
| 9032 | SOUND_PLAYER_DEAD; actual player zero-health path in STATS.C | Pending |

Trigger facts: L151 activity 1 is sector 31; L153 activity 1 is sectors 64/65; L64 activity 1 is sector 278, activity 2 is linedefs 1829/1831, and activity 201 is sector 348. L65 activity 30 has no direct sector/linedef trigger, but is **not unused**: sector 88 enters activity 7, whose flag-1 conditional branch targets activity 30 at code offset 183. This does not claim every call executes on every playthrough.

Current behavior skips unavailable originals without guessed replacements. Valid embedded native overrides remain authoritative; L151 explicitly preserves an existing embedded lift sample 1514 during import. A missing supplied original therefore does not establish that every existing native L151 save is silent.

Crossbow 1036 is live feedback: type 28 is an Archer starter, active original Store stock and an initial placement in L231, L30, L301, L32, L51, L52 and L75. Only the unavailable latch cue is silent; ammo, firing and other available feedback remain. Elmore's creature type 1036 in CREDATA.H is a separate numeric identifier, excluded from this sound census.

Death voice 9032 applies to player death in any campaign map. Death/revival, inventory and progression rules remain active; no invented death voice is supplied.

## MSG00012

Exact reference: compiled `INVDESC/DES00012`, zero-based feedback record 1 (the second record), USE trigger 2, opcode 23, data `(12,0,0)`. Its TXT identifies the legacy TOMATO item. EFFECT.C dispatches MessageDisplayMessage; MESSAGE.C constructs `MESSAGES/MSG%05d.TXT` and performs no display when that resource is absent.

No initial type 12 THING was found in the 30 canonical maps, no active original `StoreAddItem(12)` exists, and tomato is not one of the eight random starter foods. This is executable descriptor/legacy-inventory feedback, not multiplayer canned chat. The bounded census does **not** certify that every dynamic loot/creation path is unreachable. If owned and used, available munch sound 6012, food gain 500 and consumption continue; only the unavailable message is a no-op. **Decision: pending.**

## Music recovered

**All 8 music tracks are restored. TITLE is no longer a missing-resource decision.** MUSIC1 through MUSIC6 and TITLE use byte-exact supplied runtime PCM. L1 uses supplied HMI and exact MELODIC.BNK/DRUM.BNK records in an accepted deterministic native OPL render, preserving authored blanks and routing. L1 is a native OPL reinterpretation, not original SOS/device bit parity.

Evidence under `ReviewArtifacts/SinglePlayer-20261217`: `MusicReload01/Report.json`, `L1MusicReload01/Report.json`, `L1-original-bank-candidate03.json`, and `MusicTransport02/Captures/Report.json`. The last proves sixteen real-mixer cases, including fresh Town TITLE, retained adventure components and actual L1 output after its full first loop. Silent measurements do not approve subjective mix.

## Outside review checklist

- [ ] Record the 16 missing-resource decisions above. Inspect default-material exposure on affected maps; supply traceable originals if current behavior is unacceptable. No exception has been assumed.
- [ ] Review `VisualL30-03/Review.json` and its source/final PNGs, plus `VisualL301-01/Review.json` and sky/cliff/river PNGs. The original sky is purple; cliff source pixels are brown/gray. The L30 Y 23 strip was exposed using a declared temporary neighboring-floor fixture and restored.
- [ ] Review `SkyDayNight02/Review-noon.png`, `Review-midnight.png`, and `ColorFlash03/Review-source-before.png`, `Review-source-flash.png`, `Review-source-decayed.png`. Native RGB effects and 50% cloud alpha are accepted; exact indexed/DAC/TRANSLUC emulation is not claimed.
- [ ] Listen on the intended installed device: available original effects/voices, relative music/effects balance, direction, overlapping sounds and L1 timbre. `AudioMixer02/Captures/Report.json`, `CommonAudio01/Captures/Report.json` and MusicTransport02 provide objective silent WAV/JSON evidence. Automation did not play hardware audio or self-certify subjective listening.
- [ ] Inspect ordinary and airborne deaths in the final installed candidate. Native corpses retain a static downed picture and native capsule shape. Source frame-derived collision/destruction and physical continuation are tested; original multi-frame death-animation and collision-height chronology are not claimed. This document does not claim a new corpse-animation screenshot.
- [ ] Complete the final candidate installer/upgrade, visible normal-input play and publication review against the actual final hashes and fresh campaign results. This disposition is not installer approval, campaign certification or authorization to publish.

All capture paths in the checklist are relative to `ReviewArtifacts/SinglePlayer-20261217`.

## Reproduction

`python Saved/AgentWork/prepare_missing_resource_disposition.py`

`Manifest.json` binds the reused archive report, original MAP/SRP/descriptor bytes and exact references. The script preserves pending decisions and changes no native source, Content, profiles, build outputs, PLAN or LOG.
