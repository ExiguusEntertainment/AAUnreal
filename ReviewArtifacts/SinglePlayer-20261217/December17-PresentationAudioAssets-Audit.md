# December 17 steps 6?8: source-backed audit and proposed actions

This pass changes no native source, Unreal assets, maps or catalog. It launches no Unreal process and performs no playback or generation-credit requests. Reports, WAV wrappers and proposed patches remain under Saved/AgentWork. Existing accepted native RGB/lighting/50% transparency are retained.

## Immediate recovery: original runtime music

The supplied Exe/AAMUSIC folder contains original runtime PCM, not merely MIDI. SOUND.C lines 1006?1020 specifies signed 16-bit mono at 22,050 Hz. Full source data are retained; the lossless WAV wrapper does not normalize, synthesize, resample or truncate the tracks. The separate later Win32 reader contains a half-file-length bug; this proposal deliberately retains the complete supplied PCM consistent with the original streaming reader rather than reproducing truncation.

`OriginalMusic/Manifest.json` binds source byte hashes, WAV payload hashes, durations, all 30 map assignments, the current seven native music asset hashes, current ClassicHud hash and the original bank files. `prepare_original_music.py --convert` has produced seven WAVs and verified each decoded payload byte-for-byte. MUSIC1?6 durations are 109.399, 203.453, 220.756, 190.378, 201.632 and 229.178 seconds; TITLE is 125.523 seconds. DANCE/EGG are inventoried but excluded from import because no active native/source cue mapping was established.

`import_original_music.py` is ready for a central Editor commandlet. It imports only MUSIC1?6 and TITLE under the existing Music folder; guards current destination hashes; preserves existing other SoundWave settings; enables looping and PCM encoding; verifies every imported stored RawData payload and public GetImportedSoundWaveData byte-for-byte before the first save; and checks that L1 and ClassicHud were not saved/changed. It writes `OriginalMusicImport/Report.json`. This script has NOT been run in Unreal. If other work intentionally changes ClassicHud before import, rerun the pure preparation command to snapshot the current approved catalog before executing the importer.

Native assignments from L*.I:

- MUSIC1: L153.
- MUSIC2: L231, L25, L30, L32, L51, L64, L74.
- MUSIC3: L20, L301, L52, L65, L71, L73, L75.
- MUSIC4: L10, L34, L41, L531, L60, L70, L72.
- MUSIC5: L12, L151, L31, L44.
- MUSIC6: L152, L22, L40.
- L1: L61; preserve the existing asset, because no supplied L1.MUS/PCM was located.

TITLE.HMI is available now: 17,034 bytes, SHA1 54C4D8E605034F7A274EB13B0FECA7A8B186B5A2; it equals ArtFinal/MUSIC/MYNE2.HMI. TITLE.MUS is 5,535,554 bytes, SHA1 DE7CEE776C1AB7BB3713F4C9FFDEE7E130BD0F78. G Exe/Install and bundled copies agree. Therefore TITLE is a wiring/import omission, not an unavailable asset.

`original_music_town_cue.patch` is a proposed small Checkpoint.cpp change. Player.BeginPlay calls TravelState.UpdateBackgroundMusic, which presently fades out on unmapped Town. Original UPDATE.C line 168 starts TITLE at client initialization; MAP.C lines 156/298 stops/replaces music on new dungeon load; neither MapUnload nor TownUIStart has a new cue/stop call. The proposal uses TITLE for a fresh WadTown and retains an existing requested cue on Town return, while honoring any explicit custom Town catalog entry. Root must apply/review this patch centrally; no live edit was made.

The existing renderer logs identify libADLMIDI embedded bank2, ?HMI (Descent, Asterix)?; that is not evidence of the supplied bank bytes. The original MELODIC.BNK and DRUM.BNK exist and are valid sparse ADLIB-format banks, 5,404 bytes each. Hashes are C6268E3E38EAF99D0035908EE3BF14C4D52DFF50 and 97EB48F79220AA8957A25BAB5A3076380DD3791F. Their data contain 128 slots, with 10 nonblank melodic and 11 nonblank drum mappings; read-only `adldumpbank` accepts both. Dumps are saved locally. The recovered runtime PCM bypasses that timbre guess for six tracks and TITLE. L1 remains a separate adapter/rendering limitation; do not label every track?s instrumentation complete.

Central verification after applying/importing: load TITLE in fresh Town; travel Town?L30?L301?Town and check requested/playing identity, retained voice and music options mute; observe complete-loop playback using non-realtime/master-muted audio; independently reopen assets and cook/package using PCM; recheck cooked channels/rate/duration and source mapping. No broad HUD/level rebuild is needed.

## Visual route: source facts and focused acceptance

Run `audit_dec17_visual_sources.py`; results are `December17-visual-source-audit.json`. It binds L30/L301/L531 map bytes, relevant art bytes and the PNG backup inventory.

- L301.I explicitly names MUSIC3, 2BACK01.PIC and special flag 1. L531 names MUSIC4, the same backdrop and flag 1. L30 names MUSIC2 and the same backdrop without flag 1. Standard source palette makes 2BACK01 predominantly purple/magenta: e.g. RGB 72,20,76 and 97,36,101. A guessed blue replacement would be incorrect.
- L301 cliff slots are FART3 (78), tunnel slots TUNNL1 (111), water slots WATER_01 (10) and GRASS (3). FART3 source colors are brown/gray (e.g.28,28,28;24,16,0;56,24,8), not magenta. Isolate final cliff color from source albedo/material bytes before changing native lighting. Purple sky illuminating a default-lit surface is a separate native lighting decision, not evidence that source pixels are wrong.
- All L301/L531 sidedef offsets are zero. The authored L30 offset witness is sidedef 1513, lower HLYGY2, Y offset 23. Use it for real offset alignment; use the river for scrolling rather than expecting nonzero authored offsets there.
- L301 has nine water markers, eight fast-flow markers and thirteen wall-scroll markers (native nearest-side binding may merge markers). Existing PLAN recorded twelve bound scrolling sides. Keep marker count separate from native unique bound sides.
- Source .I flag 1 is load-time day/night creature selection. Its recorded arrival selection must survive revisits/save/load; it is distinct from continuous sky brightness. Existing source/native code and previous acceptance already establish that separation.

Suggested bounded current-build visual route: L30 offset strip and animated wall; L301 river floor/wall scroll plus water/current; source FART3 albedo and 2BACK01 sky at day and night; one ordinary sprite/surface at controlled dark/full sector light; checkpoint/reopen after offsets/clock/source lighting are changed; revisit and verify saved day/night creature ownership. Prior special-color Shipping mip/UV/private-view/foreground proofs remain valid and are not reopened. This audit is source evidence and a runnable route proposal, not a claim that a new rendered route was run today.

The supplied texture backup contains 544 PNG-named files; 525 pass Pillow verification, 19 do not. Examples include GRASS.png, F_SKY1.png, named SKY variants, TLS6 and WCOL variants. They must not silently replace canonical source resource data. Exact names and SHA1s are in the JSON. FART3/GRASS2 backups also use a different indexed-palette representation; filenames or expanded RGB resemblance alone do not prove original index-mask provenance.

## Remaining audio behavior

Original AREASND.C IAreaSoundDeterminePan computes yaw-only stereo pan from integer XY; group leaders own pan/voice while receiving the maximum member volume. Native Ambient.h preserves integer XY gain and leader/max-volume grouping; Activities.cpp uses Unreal spatialization with explicit source gain and pitch1.0. Script area sounds use the same native spatialized approximation. Spell area cues currently use engine falloff, unlike the source integer-XY area rule. These are concrete comparison targets, not missing sample assets.

Original SOUND.C uses 32 digital channels and optional random rate shifts: 8-bit PCM 11000+(rand & 1023)-500, 16-bit 22050+(rand & 2047)-1000. Native SpawnSound calls shown here pass pitch1.0; source cue identities/random selection are separate from random pitch and shared arbitration. Retain independent cosmetic randomness, not saved gameplay RNG, for any later pitch adapter. Do not reimplement the original mixer solely for numerical equality: verify audible left/right/rear, near/far, group-leader transitions, clipping and overlapping voices using muted non-realtime channel measurements first. Synchronization/voice policy can then be an explicit native behavior decision.

Human listening is needed for subjective relative music/effects/voice mix and perceived left/right/rear balance. We can verify source/decoded bytes, channel RMS, clipping, spatial direction, volume/radius curves, loop counts, cue identity/order and restart behavior ourselves without audible playback. No human action is needed to locate TITLE or to perform lossless wrapping. L1 bank conversion is technical work we can do, not automatically a human blocker.

## Missing-asset search and release dependency

Reproduce with `inventory_dec17_assets.py` then `audit_dec17_supplied_assets.py`. It scans 2,077 supplied archives under G AAPRG and bundled originals, including zip-contained RES/WAD payloads and both 7z texture packs. Recursive RES parsing respects absolute offsets in nested headers. 752 unique valid RES/WAD byte payloads were examined; no extraction errors remain. Only TITLE candidates were recovered among the requested names. Different Exe/newPICS/ArtFinal archives were audited independently rather than assumed identical. Loose named sound files, including padded extracted names, were checked too.

Still unavailable in this supplied scope:

- Textures MARBGRAY, AASHITTY, MARBLE1, ASHWALL2, STARTAN3, BLOOD3, CEIL3_2, FLOOR4_8.
- Sounds 5,15,1508,1510,1514 (the prior nine authored script calls), crossbow latch 1036 and player death 9032.
- Canned message MSG00012.

Keep existing embedded sound overrides and current explicit fallback/no-op behavior. Do not invent content, infer an ID from a vaguely similar sound, change original palettes, or spend generation credits. Closing these rows requires either an additional original archive/source with traceable identity and bytes, or an explicit release disposition for each unresolved resource. TITLE should be removed from the unavailable list only after its real import/playback verification succeeds.

## Reproduction

```powershell
python Saved/AgentWork/inventory_dec17_assets.py
python Saved/AgentWork/audit_dec17_supplied_assets.py
python Saved/AgentWork/audit_dec17_visual_sources.py
python Saved/AgentWork/prepare_original_music.py --convert
```

Then root centrally runs the Editor commandlet with `Saved/AgentWork/import_original_music.py`, validates its report and performs native/cooked checks. No source patch or Unreal import was applied by this audit lane.

MusicImport01 diagnostic: the Unreal WAV exporter requests a transformed copy, and its cue-chunk path performs a float/int16 round trip even with no cues. That changed 17,070 MUSIC1 samples by one LSB while leaving all intended asset files unsaved. Exporter output is therefore retained as a failed/diagnostic artifact, never accepted with a relaxed tolerance. The replacement strict proof is the read-only `AA.VerifyOriginalMusicPCM` helper proposed in `original_music_pcm_verifier.patch`.
