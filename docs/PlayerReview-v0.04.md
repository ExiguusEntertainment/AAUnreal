# v0.04 player review

**Hands-on review of v0.04 RC33 is in progress.** [Automated verification](verification/2026-12-27-RC33.md) passed on source `e57d001a`. The [first playtest](#first-playtest) identified 13 differences. The [classic interface follow-up](verification/2026-12-27-ClassicInterface.md) covers the fixes on main. The original RC33 package still has the reported issues.

For a first session, open `PlayerReview/Play-v0.04.bat` in the RC33 folder. It starts the tested package in a 1600 by 1000 window with sound. Your character saves go to the separate `PlayerReviewProfile` folder. Use the same launcher to reopen them. The primary installer check is a separate step.

Known collision follow-up: L73 has a tight descending corner near source coordinates (-1536,1184), where sectors 6 and 14 provide only 56 units of combined clearance. The original 60-unit player would refuse this crossing; the smaller native capsule currently admits it and the earned replay records six brief crush-damage events. The upward creature-contact headroom fix does not close this separate horizontal-admission issue. It remains open in PLAN.md, without user approval or a claim of original behavior.

Record the candidate name/source commit, installer checksum, character class, display resolution and audio device with your feedback. Start with 20-30 minutes of ordinary play, then continue as far as you find useful. Report anything that feels wrong, even if it is not listed here. Quest repetition and shopping are intended progression options.

## Controls reminder

- Tab toggles mouse-look mode.
- In mouse-look mode, left mouse attacks; right mouse or Enter casts.
- In cursor mode, Ctrl attacks or uses the ready item.
- The numeric keypad enters owned runes; Backspace clears them.
- F5 saves and F9 loads the active character. Save from a settled, safe position and check the game's feedback.
- Alt+N opens the Town roster.

## First playtest

December 27, 2026. These boxes are for the player's retest of the corrected build. Automated checks and muted captures are recorded separately. Leave the boxes open until the player has confirmed the behavior. For startup, launch the game normally with audio enabled. For the journal, create a new character in an empty slot.

### Town controls and feedback

The original `HARDFORM.C` keeps the lower banner active during a visit. RC33 returned from Town input setup before binding inspection, runes and casting. The follow-up shares the lower banner and right panel with the dungeon HUD while keeping the active Town service open.

- [ ] **Page buttons.** Switch between the available single-player pages using the lower buttons in Town, the Inn, Store and Bank. Return to the same service without losing the selected quest, inventory page or held item.
- [ ] **Animation and casting.** The player confirmed this occurs in Town, including the Inn, Store and Bank. Check lower HUD animation over time, select owned runes and cast a usable spell. Verify the effect, mana and feedback. A rejected cast must explain why. Check that the same click cannot also buy an item or confirm a quest.
- [ ] **Service messages.** Show greetings, quotes and action results in the tan bar at (6, 139) through (206, 148) in the original 320 by 200 layout. Check that a hover price cannot hide a new message.
- [ ] **New character help.** Show the first help page on the right when entering play with a new character. `UPDATE.C` opens journal page 0 silently at zero XP. Check that an experienced character's journal is left alone.
- [ ] **Button feedback throughout the game.** In `BUTTON.C`, pressing an enabled button shifts its face and label one pixel down and right, selects the pressed image or darkens it, and plays sample 6003. Check release and toggle states and one action per click, including on the character and quest screens.

### Inventory and equipment controls

- [ ] **Right-click inspection.** In cursor mode, hold right mouse to show the eye, move between valid and invalid targets, then release to describe the item under the pointer. Restore the previous cursor and held item. Check inventory, equipment and merchant stock. Preserve mouse-look casting. Both `LOOK` and `NOLOOK` cursors exist in `PICS.RES`.
- [ ] **Single-item swap.** Keep normal empty placement and valid stacking. If the entire drop footprint touches exactly one other item, put that item in the mouse hand and place the held item. Count distinct items, not occupied cells. Reject out-of-bounds and multiple-item overlaps without changing ownership, counts or positions.
- [ ] **Shift-click sale.** Shift-click a player inventory item to sell it once through the active merchant's normal pricing and acceptance rules. The Bank buys rings and amulets. Check accepted and rejected types, quantity, proceeds and persistence after saving.
- [ ] **Alt-click pickup.** With an empty mouse hand, Alt+left-click a reachable world pickup. Equip class-eligible gear in an available slot, otherwise try inventory. Do not displace worn gear. Left Shift takes precedence and goes straight to storage. Check a full bag and an occupied slot. The reference path runs from `CONTROL.C` through `ClientRequestTake` to `InventoryTakeItemFromWorld` in `INVENTOR.C`.

The two available copies of the original inventory and store code show stacking, price quotes and sales of held items. Neither copy confirms the single-item swap or Shift-click sale. The follow-up implements both as requested. The Alt shortcut is confirmed for world pickups only.

### Classic artwork and text

- [ ] **Town Hall and quest text.** Lower the affected text by one original pixel. `TOWNUI.C` gives the box origins and `TXTBOX.C` draws glyphs at the cursor plus (1, 1). Compare title, goal, rewards, scrolling notes and dialogue at native and scaled sizes. Keep button hit areas fixed.
- [ ] **Equipment percentages.** All eight fields in `EQPBAR` contain a printed `0%`. Clear and redraw fields 500 through 507 from `BAN00002.FRM` before drawing each value once with the original inset and colors. Check empty and equipped slots in both Town and a dungeon. The overprint alone gives no reason to change armor calculations.
- [ ] **Bank ring colors.** Animate the glow pixels while leaving the metal and background alone. The four initial rings use palette index 250 for item 426, 254 for items 427 and 400, and 247 and 248 for item 432. Compare frames against the glow channels in `COLOR.C`. Native RGB masks are suitable.

### Startup

- [ ] **Title sequence.** On a normal cold launch, show `COMPANY`, `PRESENTS` and `BEGIN1` in order with the supplied `TITLE` music and lightning cue 3501. Check timing, skipping and transition to character selection without overlapping music. The three 320 by 200 screens and both sound effects (3501 and 6003) are present in the original archives. Keep Unreal's loading banner suppressed during automation.

## Second playtest

The second round covers the December 27 playtest of main after the first fixes. Use a build containing the [second follow-up](verification/2026-12-27-ClassicInterface2.md). The following items remain open for hands-on review.

- [ ] Let the title finish. The illustrated Exiguus story card follows the main title for five seconds. On another start, check that skipping still goes to the roster.
- [ ] Select Adventurer and load the preview. A character saved with no belongings should still be playable. Verify that the preview keeps the inventory empty.
- [ ] Check the purse and Bank counts on Finances, the Inventory load and page labels, and the Ammunition counts. Check the shadows and placement against the field borders.
- [ ] Watch the colored pixels on the starting Bank rings and on enchanted Store items over several seconds. Check that Iron Chain Mail Leggings fit inside the item box.
- [ ] Drag the Notes scrollbar by the thumb, including with the pointer outside the track. Release it and check that moving the mouse no longer scrolls. Try a long Town Hall description or another scrollable panel too.
- [ ] Check the original backing on unowned rune keys and behind the selected runes before and after clearing a spell.
- [ ] At the Bank, deposit a row with the left arrow. Withdraw one coin with the right arrow. Try a smaller denomination that requires change and a larger one that exceeds the balance.
- [ ] Open COM in single player. Select a class phrase and press Say. Try typing a message and pressing Enter. Check the voice with audio enabled and make sure typing does not enter spell runes.
- [ ] Close a service with its X, then use the Town Hall X. Check that the roster opens and the named character retains the new balance on reload.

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

The isolated rehearsal passed with its own application identity. Before testing the primary installer or an upgrade, preserve existing saves and confirm the installer checksum against the [RC33 report](verification/2026-12-27-RC33.md).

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

**Final review is pending.** The first session identified open gameplay, visual and audio issues. Only missing-resource retention is approved for the v0.04 preview. Gameplay and listening acceptance, primary installer or upgrade review, and publication approval remain separate decisions.
