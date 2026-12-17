# Defeat, status and feedback source audit

Scope: December 17 roadmap steps 4 and 5. This is implementation/source evidence; newly added regression groups have not yet been executed by this lane. Root owns compilation, assets and native acceptance.

Original references use `G:/lshields/Projects/AAPRG/lshields/AA/AA/Source` and the supplied original Include/ArtFinal resources. No external original was modified.

| Rule | Original evidence | Native finding/action |
|---|---|---|
| Death-time vitals and item drops | STATS.C health loss primes full health/half mana/zero poison before CLIENT.C3133 ClientDied | Existing native implementation already follows this ordering. Keep current drop option, retained rune ownership and dead-save migration. |
| Revival input/timing | CLIENT.C1875 revives on Space RELEASE; ClientRevive3182 teleports then changes dead state/stance without resetting vitals/effects | Existing native input/revival does this. New StatusRevivalSourceContract checks actual press/release, moved floor, blocked headroom/retry and surviving paralysis owner. |
| Paralysis | STATS.C888 applies SPEED_MOD -120 for700 source ticks, sharing StatsTakeDamage owner with Slow; stats clamp speed to10 | Existing legacy saved paralysis kind is interpreted as speed -120 rather than disabling input. Existing cross-effect tests cover positive speed, replacement by Slow and expiry; new actor case connects it to defeat/revival. |
| Weapon READY cue | EFFECT.C169?185, EQUIP.H subtype2/3/4 and SOUNDS.H4011/4010/4009 | Added source sheath cue in original descriptor order, only for nonzero base damage. Native carried originals do not carry a source ScriptHandle; custom scripted inventory is outside this mapping. Root refreshes three exact PCM resources. |
| Dispel chronology | EFFECT.C1661 removes equipment owners, selects one temporary owner, then restores equipment; INVENTOR.C4250/4274 brackets rebuild with EffectSoundOff | Added per-player scoped suppression of startup opcode5, sheath opcode1 and local-sound opcode25. Unconditional raw-stat/message/area-sound/explicit-flash handlers stay active. Saved root integration patch moves temporary stop messages before reREADY. |
| Equipment UNREADY messages | EffectStopPlayerEffect1397 is unconditional, even inside EffectSoundOff | Added descriptor-owned stop messages for actual equipped removal/swap and Dispel. Source totals include temporary and equipped owners; Earthbind-suppressed flight owners are excluded. No gameplay ownership is mutated by presentation. |
| Typed damage color | STATS.C1100?1160 emits ordered per-element ColorAddGlobal after final health loss | Added exact source element order, division by number of elements, signed negative-shift rounding and saturation at each individual color call. Root patch places it after ReceiveEncounterHit and behind existing invulnerability/special gates. Native RGB composition remains accepted. |

Focused new groups: `EquipmentFeedbackChronology`, `TypedDamageFeedback`, `StatusRevivalSourceContract`. They exercise actual player operations and source descriptors; the actor portions require the root Player integration patch. Existing codec/save ownership and current RNG are unchanged.

Explicit differences/remaining disposition:

- Native revival stays defeated when the entrance is blocked and retries on another Space release. Original retries the same login start four times, then clears dead state even if teleport failed. Keeping the native safety correction prevents revival inside a blocker.
- Original fixed-point physics/stance interpolation versus continuous native CharacterMovement is an accepted boundary; a new numerical physics rewrite is not required by these timing checks.
- RGB palette-flash composition approximates the indexed DAC renderer as previously accepted. The new work corrects observable source cue chronology without reopening indexed rendering.
- Newly observed, not implemented in this first batch: source first-poison-only warning versus repeated native generic warning; one-render damage-smack yaw offset; persistent dead-state palette filter. Root has the exact findings for follow-up.
- Local-player voice channel uses Unreal procedural playback. Exact pan/pitch/device listening and multiplayer delivery belong to the separate audio/client work; muted tests do not constitute human listening acceptance.
