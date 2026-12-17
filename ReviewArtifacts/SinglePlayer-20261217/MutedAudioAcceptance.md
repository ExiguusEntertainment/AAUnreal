# Objective silent audio acceptance proposal ? December 17

Prepared from supplied source and UE5.6 code. Native executions, imports and subjective listening remain pending. No hardware playback was run.

## Source contract

- AREASND.C684?716: CalculateDistance on signed integer XY, ignoring height. Inside radius: floor(maxVolume*(radius-distance)/radius). At/outside: looping zero; one-shot10 (including the source boundary discontinuity).
- AREASND.C734 onwards: group leader receives maximum member volume; pan remains leader location, not whichever member supplied maximum gain.
- AREASND.C852?882: MathArcTangent(dx,dy), subtract0x4000 and source player angle, fold unsigned16-bit angle and shiftleft1. This is a triangle pan; front/rear are not separate filtered channels. Exact authored arctangent table is first131072bytes of Exe/MDAT.RES, loaded by3D_TRIG.C.
- SOUND.C IMixer: left=sample*(65535-pan)/65536; right=sample*pan/65536, signed division towardzero. Final volume and clipping are separate. Source SDL clamps summed output to?32767. Native mixer RGB-style approximation is accepted, but no claim of bit-identical device summation.
- SOUND.C MAX_SOUND_CHANNELS32; IAllocateBuffer takes first free, returns BAD when exhausted. No active-channel theft. AREASND.C chooses loudest unassigned; equal-volume ties choose last source-list entry; stops admission after first failure. Existing active voices remain until silent/completed.
- AREASND.C638?664 explicitly disables frequency variation for LOOP, enables it for ONCE, restores prior flag. SOUND.C rate for unsigned8bit:11000+(rand&1023)-500; signed16bit22050+(rand&2047)-1000. New Saved patch affects existing native unsigned8 area sounds, not a nonexistent generalized16bit input format. Cosmetic audio randomness must not consume gameplay RNG.

## Existing evidence to reuse

AAOriginal.WAD.Audio.AmbientMarkerSource, AmbientSpatialGroups, AmbientMigration, AmbientMutedPlayback, ScriptAreaGain and ScriptAreaSource already test source tables/XY/group/lifecycle. MutedPlayback says explicitly when no audio device exists; it is not an RMS/pan capture. New Saved source_audio_xy_pan_pitch.patch adds SourceAudioPan, SourceAudioPrivateViews and SourceAudioChannels. Their native results are pending central execution.

## Silent real-mixer route

Launch a separate bounded review process with `-DeterministicAudio`, NOT `-nosound` or `-nosoundaudio`. AudioDeviceManager.cpp478?494 selects NonRealtimeAudioRenderer. This device writes no hardware output. Its actual callback generator is FMixerPlatformNonRealtime::RenderAudio. Use `au.nrt.RenderEveryTick=1` for normal world ticks (restore cvar afterward), and assert actual mixer platform API equalsNonRealtime before any test sound. Fail closed if another module/device is selected.

Use UAudioMixerBlueprintLibrary::StartRecordingOutput(World,seconds,nullptr), then StopRecordingOutput(...,EAudioRecordingExportType::WavFile,name,SavedDirectory,nullptr). This records real master-submix output with normal component/options gain and spatial production path. Wait for asynchronous WAV completion, assert nonzero length/expected format, then close process. Do not set FApp volume0 or mute Effects in this measured process: that measures silence and cannot prove mix; safety comes from the silent device. Keep separate native unit tests FApp-muted as before. No automatic playback of recorded WAVs.

A bounded review helper should use isolated declared fixture World/one real original source3008fireplace sample, normal NativeWadLevel ambient tick, no campaign profile. Suppress unrelated music/components. Record WAV plus DescribeWadAmbientAudio JSON for each case and exact source SHA, gain, pan, pitch, listener root yaw, control/camera pitch, sample window, platform API and option state. Restore all cvars/options and destroy only fixture actors. Output fail if fewer than expected nonzero frames; never call a missing recording success.

Cases: left/right equal-distance mirrors; front/rear equal-distance pair; source rotated with root yaw while camera pitch/roll changes independently; center/half-radius/inside-edge/exact-radius/outside; large positive/negative vertical separation; group member max shifts while leader position stays; Effects gain1/.5/0/resume and Music independent; one-shot known duration/pitch range;32active voices then33rd refused and one freed/reused. For RMS ratios repeat same source start/window and integer frame boundaries. Use source pan channel coefficients to predict L/R RMS. Existing source PCM is not a sinusoid: don't infer exact pitch from zero crossings; validate configured rate bounds plus a separately declared narrow-band diagnostic tone or cross-correlated source resampling. The tone is a controlled test input, not a replacement game asset.

Analyze each recording without playback:
`python Saved/AgentWork/analyze_muted_audio_capture.py capture.wav --trim-start .25 --trim-end .25 --output metrics.json`

Analyzer reports per-channel RMS/dBFS/peak/DC, rail sample counts, stereo correlation, L/R ratio, durations and hashes. Rail hits alone are not proof of newly introduced clipping: original supplied MUSIC PCM already has rail samples. Compare isolated source/render baseline and summed mixes, and report source saturation separately. RMS is not a listening acceptance. Human review remains tonal balance, musical preference and perceived nuisance; exact source bytes/routing/direction/gain/transport can be verified independently.

## Remaining L1 source-bank technical task

No original L1.MUS was found. Original L1.HMI exists; source SOSEZ.C loads supplied MELODIC.BNK and DRUM.BNK, while old nativeL1 was rendered with libADLMIDI embeddedbank2. That approximation is not a human dependency: a bounded source-bank render can be implemented.

Saved render_l1_original_bank.py is a NONIMPORTED prototype: default audits both original BNKs only; explicit--render performs offline libADLMIDI DLL synthesis to WAV without a hardware device. It uses the supplied installed adlmidi.h public dynamic-bank API and documented upstream BNK register conversion [load_bnk.h](https://github.com/Wohlstand/libADLMIDI/blob/master/utils/gen_adldata/file_formats/load_bnk.h). It maps all128 physical records, preserves blank records instead of filling with guessedGM instruments, uses HMI volume model10 and no loop. Both banks declare127 used/total despite128physical records; physical127 is retained and flagged for independent note/program-trace acceptance. Voice tail delay1s/300ms in prototype is explicit, not an original SOS driver claim. Program/drum-note routing and OPL scheduling/emulator remain to verify; do not import a proposed render blindly.

Reproducible read-only audit already ran:
`python Saved/AgentWork/render_l1_original_bank.py --melodic Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/MELODIC.BNK --drum Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/DRUM.BNK --output Saved/AgentWork/L1-source-bank-register-audit.json`

Root may run the prototype OFFLINE (no UE/assets) with same arguments plus:
`--render --dll Saved/PlayableLoopsAudioTool/libADLMIDI/bin/libADLMIDI.dll --hmi Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal/MUSIC/L1.HMI --output Saved/AgentWork/L1-original-bank-render.json`

Before promotion: verify DLL/APIbank readback and all used MIDI programs/drums against source records, no embedded fallback, bounded tail/end, nonzero output, peak/RMS, identical second render/hash, and audit source-bank127 semantics. Then wrap/import only L1 to a candidate path, preserve existing L1.uasset/settings/hashes, compare transport/cooked decode, and have human compare source timbre/mix if desired. Other seven tracks use exact supplied runtime PCM; do not re-synthesize them.
