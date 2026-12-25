# v0.04 player review

Status: pending hands-on review. Use the exact candidate supplied after automated verification; earlier packages and checkpoint demonstrations do not approve the final build. This checklist supports the [single-player acceptance boundary](SinglePlayerAcceptance.md).

Known collision follow-up: L73 has a tight descending corner near source coordinates (-1536,1184), where sectors 6 and 14 provide only 56 units of combined clearance. The original 60-unit player would refuse this crossing; the smaller native capsule currently admits it and the earned replay records six brief crush-damage events. The upward creature-contact headroom fix does not close this separate horizontal-admission issue. It remains open in PLAN.md, without user approval or a claim of original behavior.

Record the candidate name/source commit, installer checksum, character class, display resolution and audio device with your feedback. Start with 20-30 minutes of ordinary play, then continue as far as you find useful. Report anything that feels wrong, even if it is not listed here. Quest repetition and shopping are intended progression options.

## Controls reminder

- Tab toggles mouse-look mode.
- In mouse-look mode, left mouse attacks; right mouse or Enter casts.
- In cursor mode, Ctrl attacks or uses the ready item.
- The numeric keypad enters owned runes; Backspace clears them.
- F5 saves and F9 loads the active character. Save from a settled, safe position and check the game's feedback.
- Alt+N opens the Town roster.

## Normal play

- [ ] Movement and mouse look feel comfortable, including the requested vertical mouse direction. Walking, jumping, stairs and liquids behave consistently. Trees and other flat objects remain aligned with the camera when sidestepping close to them.
- [ ] Walls, steps and corners remain opaque at close range. Check the first church approach on L30 if convenient; note clipping, sticking or repeated texture flicker.
- [ ] Doors, switches, moving floors and ceilings give understandable results without trapping the player unexpectedly.
- [ ] Combat, spell costs, potion use, damage/status feedback and enemy pressure feel reasonable. Distinguish an ordinary combat loss from an input, collision or recovery failure.
- [ ] The classic HUD, inventory, Bank and Store have readable fonts, scrolling text, correct buttons and understandable item ownership. Try one pickup, equip/use, purchase and Bank deposit/withdrawal.
- [ ] Lighting remains readable across rooms and day/night changes. Check texture offsets, animated surfaces, special colors and sprite transparency. Native RGB effects and half-alpha clouds are accepted; exact indexed color blending is not required.
- [ ] Save, quit and relaunch. Confirm the same character, earned progression, items, money, quest result and meaningful door/pickup state return. Reopening a completed result must not pay its reward again.

Useful later campaign checks are Exiguus and skeleton pressure on L12, the plate/current route on L52, and flight expiry with usable healing/protection on L73. These are additional review targets, not a requirement to reach them before giving initial feedback. Native corpses currently use a static downed picture and capsule; report a player-visible problem without assuming original multi-frame death timing is implemented.

## Listening

Automation stays muted. For your session, enable music and effects on the intended speakers or headphones and set comfortable levels.

- [ ] Music, combat, footsteps, interfaces and available voices have useful relative levels, direction and overlapping-sound behavior. Note absent, distorted, late or excessively loud cues.
- [ ] Town/quest transitions and music loops are smooth. L1 uses supplied original instrument banks with native OPL rendering; judge its sound while retaining that declared difference from original hardware.

## Installer and upgrade

The agent will bind the final candidate and preserve existing saves before testing. An isolated install/uninstall rehearsal uses a separate application identity and does not replace this visible review.

- [ ] The supplied installer identifies the intended version and location, completes without an unexplained error, and creates working requested shortcuts.
- [ ] Launch from the installed shortcut into a visible normal game window. Character creation, input, settings and a fresh save/relaunch work.
- [ ] If upgrading an existing installation, its characters/saves remain available and there is no unintended duplicate primary application entry.
- [ ] Review the agent's isolated uninstall/preservation result. Do not remove your primary game or personal saves merely to complete this checklist.

## Missing-original decisions

On December 24, 2026, the user approved retaining the documented current fallbacks, silence and message no-op for all 16 resources in the v0.04 preview. The [preview approval record](../ReviewArtifacts/SinglePlayer-20261224/MissingResourceDisposition-PreviewApproval.json) binds every exact resource ID and behavior to the unchanged original manifest. The [original disposition review](../ReviewArtifacts/SinglePlayer-20261217/MissingResourceDisposition/DispositionReview.md) retains the affected maps, source references and historical pending state; the separate approval record supplies the current preview decision. No original was recovered, and recovery follow-ups remain open:

| Group | Resources | Current behavior |
| --- | --- | --- |
| Eight textures | MARBGRAY, AASHITTY, MARBLE1, ASHWALL2, STARTAN3, BLOOD3, CEIL3_2, FLOOR4_8 | Existing default surface material; geometry and UV/script behavior retained. |
| Seven sounds | 5, 15, 1508, 1510, 1514, 1036, 9032 | Missing supplied cues are skipped; available embedded native overrides remain authoritative. |
| One message | MSG00012, legacy tomato-use feedback | No message; available eating sound, food gain and consumption continue. |

This approval covers missing-resource retention for the v0.04 preview only. It does not approve gameplay acceptance, visual/play/listening review, the primary installer/upgrade or publication. All eight music tracks are restored; TITLE is not a missing-resource decision. HighRes PBR reinterpretation and multiplayer are separate work.

## Feedback format

For each issue, record: **candidate/build; class; map and nearby landmark; action; expected result; actual result; whether it repeats; relevant save or screenshot if convenient.** For sound, add the audio device and music/effects settings.

Final review result: **pending**. Missing-resource retention is approved only for the v0.04 preview. Human visual/play/listening review, installer/upgrade acceptance and publication approval remain pending as separate outcomes; unchecked items remain open.
