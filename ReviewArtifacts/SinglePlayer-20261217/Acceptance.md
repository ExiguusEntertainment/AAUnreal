# Single-player roadmap acceptance, December 17

Steps 1-7, 9 and 10 have bounded native evidence. Step 8 still needs a missing-original release disposition. Fresh Shipping campaigns (11) and installer/player/release acceptance (12) remain separate gates; the older campaigns and the earlier installer rehearsal do not satisfy them.

## Current v0.04 candidate: RC11

[RC11 payload verification](RC11/PayloadVerification.json) passes all 33 hashes, the exact package file set and the 421,297,190-byte installer checksum. Package source is `90c38e61`; native inputs match the 429-test Editor59 run. Executable SHA256 is `84a4676b080b45730dc4bf42af9c4a2dc34bb17d0d91518c457264899b8bdaa7`. The installer remains uninstalled and unpublished.

[Fresh logical Priest10](../Loop13-Shipping-Priest-20261217-10/FailureSummary.json) completed quests 0 and 1 plus two legitimate funding replays, then stopped at L153 return door 193 after 14 distinct maps/20 visits, with no defeats. It remains incomplete. Actual ordinary input/physics/resources and native history are preserved; this is state/input verification, not rendered-image proof. Fresh Paladin03 has not started. The bounded door improvement below requires a new coherent candidate. Neither class has final acceptance yet; reload, installer review and publication remain separate.

### Earlier RC10 candidate

[RC10 payload verification](RC10/PayloadVerification.json) passes all 33 file hashes, the exact package file set and the 421,466,085-byte installer checksum. Package source is `6673ff49`, including the verified Paladin river correction; its native inputs passed the 429-test Editor56 run. The executable SHA256 is `5dbf4339af3b8d622af6de801e9cc1535f151f51116eff344c2ec91e7eb5586f`. The [installer](RC10/BuildResult.json) remains uninstalled and unpublished. [Fresh Priest09](../Loop13-Shipping-Priest-20261217-09/FailureSummary.json) subsequently failed in L22 after the exit plate, with no successful quest return. Its actual 218-snapshot history, untouched saves and unrevived defeat are preserved. Fresh Paladin03 has not started. Neither class has final acceptance; the supply strategy below needs a new coherent candidate.

RC09 failed at Shipping linking because F: was full; [failure evidence](RC09/BuildFailure.json) is retained. [Relocating only generated intermediates](GeneratedIntermediateRelocation01.json) to M: behind the original junction paths freed about 9.8 GiB without relocating source, content, profiles or evidence. The clean RC10 retry passed linking, cook, package and installer build. Installer review, final reloads and publication remain separate steps.

### Earlier RC08 candidate

[Payload verification](RC08/PayloadVerification.json) passes the exact package file set, all 33 file hashes and the 421,257,338-byte installer checksum. The package embeds runtime source commit `44025364`; [build results](RC08/BuildResult.json) record the immutable output. It has not been installed or published.

[Fresh Priest08](../Loop13-Shipping-Priest-20261217-08/FailureSummary.json) completed the first quest, then stopped at L20 action 46 after a real defeat. Revival was not requested: its recorded trail was not proved grounded, so the existing recovery guard refused to invent a route. Actual aliases, native failure and observer data are archived with hashes; this attempt remains incomplete. A [separate rendered replay](EarnedL20FirstEntryRender01/Acceptance.json) of its actual earned L20 entrance completed the original switches, jump, pressure plate and L60 arrival without code or resource changes. That diagnostic does not replace fresh campaign acceptance. [Rendered Paladin02](../Loop13-Shipping-Paladin-20261217-02/OperatorStop.json) used the same immutable RC08 payload, but was operator-stopped after at least ten real minutes without an observed transition from L301. No native fatal-error or defeat is claimed; exact driver/pose telemetry is being added before diagnosing that stall. Acceptance remains open for both classes until native and independent observer completion pass.

## Native code and saved content

- [Acceptance contract](../../docs/SinglePlayerAcceptance.md) defines original gameplay rules and the accepted native RGB, transparency, continuous-physics and evolving-RNG boundary.
- [Automation05](Automation05/Results.json) passes all 414 WAD tests after corpse metadata refresh and the final shared area-audio correction. [Separate real-device cases](CommonAudio01/Results.json) verify the audio callbacks that intentionally require a NonRealtime device.
- [Editor18 source/module snapshot](Editor18-SourceInputs.json) binds the final native inputs used by the current verification.
- [All-class lifecycle](ClassMatrix/NativeEvidence.json) covers eleven frontend-created classes, actual equipment/rune ownership, progression and independent-world disk restoration. Controlled probes are not earned campaign resources.
- [Existing Exiguus archive review](ExistingExiguusArchive-Review.json) records boss health samples, skeleton pressure and resource use without launching another standalone fight.
- [Metadata Apply02](ObjectMetadata/Apply02.json) and [fresh Verify02](ObjectMetadata/Verify02.json) check 542 original descriptors plus death-frame attributes; preservation reports protect every other Content file.

Ground destination masks, source facing delays/blocked turns, saved steering state, NPC friction/current/gravity, synchronous hanging-ceiling mounts, corpse gravity/support/current/collision, death phases, status/revival rules and ordered equipment/Dispel feedback have actual actor/checkpoint regressions. Unknown/custom corpse fallback remains disabled rather than being forced into unsupported falling.

## Rendered source checks

- [L301 source/final/river proof](VisualL301-01/Review.json): original purple sky and brown/gray cliff pixels, identical-view source albedo versus saved material, temporal water UVs and height-gated southwest current.
- [L30 exact Y 23 strip](VisualL30-03/Review.json): original HLYGY2 lower band is canonically hidden, exposed only with the declared temporary neighboring-floor fixture, sampled from the textured face, and restored. No authored texture offset/material is changed.
- [Natural day/night settling](SkyDayNight02/Review.json): original 255/35 outdoor levels after normal feedback ticks, with noon/midnight PNGs.
- [Final viewport flash](ColorFlash03/Review.json): actual W entry into source sector 350/activity 211, source timing/once/private-view behavior, all 96 ring pixels and 8,600 HUD pixels, world composition and decay. Exact bitmap proof uses an even integer HUD scale; fractional rendering is supported separately.
- [Transition GPU memory](TransitionMemory-Acceptance.json): two repeated real-RHI map cycles, zero repeat-cycle texture growth, valid per-PID dedicated/shared measurements. No accumulating or over-budget condition reproduced; no speculative fix applied. This is not a full traversal FPS benchmark.

## Original audio and silent real mixer

[AudioMixer02](AudioMixer02/Results.json) passes the real NonRealtime device proof and actual 32-voice admission/reuse test. [Capture measurements](AudioMixer02/Captures/Report.json) cover source integer XY gain/yaw pan, left/right/front/rear, height, group ownership, options and two loop seams. No hardware audio was played.

[CommonAudio01](CommonAudio01/Results.json) passes actual shared item/weapon/spell/impact callback pitch and the source common-area mixer path. [Common-area captures](CommonAudio01/Captures/Report.json) include source radius/volume, pending zero-gain admission and the same voice following a moving/turning listener. Cosmetic audio randomness does not consume saved gameplay RNG.

Seven tracks now use the exact supplied runtime signed-16 mono 22,050 Hz PCM: MUSIC1-6 and TITLE. [Fresh reload proof](MusicReload01/Report.json) verifies stored RawData and public imported PCM byte-for-byte. [L1 source-bank routing](L1-authored-routing-audit.json), [deterministic render acceptance](L1-original-bank-candidate03.json), and [fresh L1 reload](L1MusicReload01/Report.json) preserve source instrument banks, authored blank notes and the seven original PCM packages/catalog. L1 is a declared native OPL reinterpretation, not original SOS/device bit parity.

[MusicTransport02](MusicTransport02/Captures/Report.json) passes sixteen real-mixer cases: fresh Town TITLE, all seven adventure cues, the SAME component retained on return to Town, and actual L1 output after its full first loop. Every capture has nonzero PCM. Subjective mix and installed-device listening remain outside review.

## Declared limits and release gates

The original fixed-point navigation/mixer and exact indexed renderer are not reproduced bit-for-bit. Corpses retain the existing static native downed pose/capsule shape; source death-frame collision/destruction and physical continuation are restored, while original multi-frame death-animation/capsule-height chronology is not claimed.

Source-only census finds no canonical damaging wall-animation state or authored nondefault sector gravity/Z-flow to implement speculatively. Full original navigation-package numerical equality is outside the agreed boundary.

The supplied archive search still lacks textures MARBGRAY, AASHITTY, MARBLE1, ASHWALL2, STARTAN3, BLOOD3, CEIL3_2 and FLOOR4_8; sounds 5, 15, 1508, 1510, 1514, 1036 and 9032; and MSG00012. Retaining existing documented fallbacks/missing-sound behavior for this release needs explicit disposition. TITLE was recovered and is no longer missing.

Earlier failed fixtures, importer decoder ensures and the failed commandlet music measurement remain preserved. Import package bytes and fresh reloads pass; the music measurement passes in ordinary automation on the real silent renderer. A native exit code alone is never counted as success.

Human visual/play/listening review, the interactive installer/upgrade check and approval to publish remain explicit gates. HighRes PBR texture generation and multiplayer steps 13-21 are separate work.

## Fresh Shipping candidate status

The v0.04 RC02 installer was built from source commit `d82021afde761ad4099931da03399021ca4f0330`. It is 421,172,428 bytes, SHA-256 `f4741415e38637bf9b7182a4b4aa97326e0118e1f6e825ad59089e8db8c549a4`. The existing published v0.03 release is preserved.

[The first fresh Priest Shipping attempt](../Loop13-Shipping-Priest-20261217-01/PreservedFailure/Preservation.json) stopped at the initial L30 ranged-hit verifier. Its immutable failure save contains XP 0, health 1,548 and the expected early route position. The verifier required a later exact health snapshot even though normal regeneration or a second projectile can change it. A verifier-only correction records the actual resolved damage transition; it does not alter combat, resources or the campaign save. Compilation and a new fresh campaign remain pending.

Editor19 compilation then failed during system commit exhaustion: [the measured memory report](BuildMemoryFailure.json) records about 1 GB of available commit and about 72 GB held privately by Google Drive. No user application was terminated or system setting changed. The user has been asked to restart Drive before further native builds.

The memory blocker subsequently cleared: available commit recovered to about 53 GiB and Google Drive private memory fell to about 1.2 GiB. [Editor20 acceptance](Editor20-Acceptance.json) records the successful four-worker Editor rebuild (120.91 seconds) and [the focused ranged-transition regression](RangedObserver01/Results.json), one passing test with native exit 0. The source/module snapshot and compressed build/test logs preserve the exact inputs. This verifies compilation and the bounded transition rule; a new Shipping package and fresh campaign remain pending.

[The missing-original disposition](MissingResourceDisposition/DispositionReview.md) lists all eight textures, seven sounds and one message with exact source references. All sixteen human decisions remain pending in its manifest. This candidate has not been installed or published and does not close steps 8, 11 or 12.

### RC03 packaged build

[RC03 payload verification](RC03/PayloadVerification.json) passes all 33 payload hashes and the exact file set. The v0.04 Shipping package was built from `1d21b796`; its native executable SHA-256 is `fa39b03d88bbeed044b077f67ea5aa0f42181586d6be5868bc9177549dfee290`. The installer is 421,204,285 bytes, SHA-256 `446bf2196a649d854be1e54435ae83e72d631aec6af9a81b8611d071f9f1e361`. Build/cook/package and Inno compilation succeeded. Old temporary cook-directory cleanup warnings are retained in the build log. Installation and publication remain pending.

The first RC03 Priest attempt used NullRHI and stopped at route point 14/action 6. [Its preserved diagnostics](../Loop13-Shipping-Priest-20261217-02/PreservedFailure/Diagnosis.json) identify the source dagger pickup, after the ranged/cover/healing sequence. The real opaque-pixel pickup helper intentionally requires a rendered viewport. This corrects the earlier position-only diagnosis: the ranged-transition change hardens that check, but was not established as the original failure's cause. No gameplay or collision change is needed for the viewport configuration issue.

A distinct fresh Priest attempt `Loop13-Shipping-Priest-20261217-03` uses the existing offscreen rendering mode with the unchanged RC03 payload. Its dagger and Guardian captures confirm passage beyond the pickup gate. The full Priest and Paladin campaign results remain pending until their native and independent observer reports pass.

### Gate observation and campaign driver corrections

The rendered RC03 Priest attempt reached the exit switch but failed its slide-timing assertion at point 72. Its [preserved report](../Loop13-Shipping-Priest-20261217-03/PreservedFailure/Preservation.json) has no observed slide ages; the normal failure-save guard did not produce an alias. The logged [pre-fix Editor gate proof](GateTiming02/GateProof.json) instead passed at 1.467/2.900 seconds. The RC03 Paladin also passed that gate and saved its normal checkpoint before a [controlled stop](../Loop13-Shipping-Paladin-20261217-01/ControlledStop.json). None of these partial runs is a completed campaign, and this evidence does not establish a production script defect.

Code review found that named combat could reset the generic progress clock and skip gate observations while the source activity kept running. The verifier now arms an independent clock immediately before normal switch input, samples real surface/earthquake transitions before combat interruptions, and retains the original delays and 0.085-second tolerance. The named driver also shares the existing timed-puzzle input priority: enemies remain active while the bot completes the switch/corridor sequence. These are review-driver corrections, with no combat, inventory, resource, encounter or collision change.

[Editor21 acceptance](Editor21-Acceptance.json) and [eight focused review tests](GateObserver01/Results.json) pass. The damage test now uses the actual logged 300-raw/294-resolved Guardian transition; the earlier two-326-hit explanation was an unsupported inference from final health and has been corrected. Opt-in functional RHI mode retains real viewport/projection/opacity/input with reduced process-only lighting. Default-quality visual acceptance remains separate. A coherent new Shipping candidate and fresh complete class campaigns are still required.

### RC04, logical viewport and actual movement blockers

[RC04 payload verification](RC04/PayloadVerification.json) passes all 33 files. Its installer is 420,989,263 bytes, SHA-256 `688b7a8b990c11e5b3e144425f67a930d05ee73e73eb408a8c468c8cc92a184a`; native executable SHA-256 is `9badf283192b7f6963f64cd7a4c4d263e68538471e21e79cf4ccf7ab78c875e0`. It was built from `ac427b19`, without installation/publication. Its fresh Priest passed source gate timing and saved a checkpoint, then stopped on a walking waypoint. [The preserved gate report](../Loop13-Shipping-Priest-20261217-04/PreservedFailure/Saved/ShippingRehearsal/GateObservation.json) measures 1.500/2.933 seconds, within unchanged tolerance, with real earthquake onset.

[The actual rendered failure snapshot](Walk76Render01/MovementFailure.json) identifies a living, solid Druid 1019 immediately in front of the player. Input, floor support, paralysis and inventory state were valid; no authored wall caused the stop. The driver now extends its existing physically swept, melee-visible blocker handling to pending route goals. [The same earned checkpoint replay](Walk76Render02/SemanticAcceptance.json) defeats the Druid through normal combat and reaches L301 at level 2 / XP 2,775. No actor is hidden, relocated or weakened. Original final Druid death art is passable, and no corpse rule changed.

The opt-in logical viewport supplies real Engine projection and mouse coordinates under NullRHI. It preserves normal source opacity, range, walls and E pickup; no direct take is substituted. [Actual first-map component proof](LogicalFresh01ShippingRehearsal/ViewportComponentAcceptance.json) records dagger/berry collection, inventory ready/use, zero RHI initialization and restoration. [The next diagnostic](LogicalFresh02ShippingRehearsal/ViewportComponentAcceptance.json) also retains viewport ownership across L30/L301/L531. [All nine focused review tests](LogicalViewportUnit01/Results.json) pass. These are functional input/projection checks, with no rendered-frame claim.

That additional fresh Editor diagnostic died in L531 after dropping from the intended ridge. [The source corridor check and actual earned replay](RavineHighGround01/RidgeTraversalAcceptance.json) replace unsafe guidance segments with a full capsule/arrival corridor on source sector 14. The normal replay passes the three jumps, door 24 and real travel into L31 and L22. Its outer diagnostic budget ended during later L22 recovery; it does not complete a quest or campaign. Existing NPCs and game rules remain unchanged; the proposed extra ravine combat mode was not applied. Fresh Shipping campaigns on the coherent next candidate remain the open acceptance goal.

### RC05 and mounted pickup guidance

[RC05 payload verification](RC05/PayloadVerification.json) checks all 33 packaged files and the 421,220,075-byte v0.04 installer. The installer SHA-256 is `9c0cbae94b3cff6dd26a2a8de190f3fd06f9d5f1ea144421c42ea47997181e5e`. It remains uninstalled and unpublished. Its fresh Shipping Priest completed quest 0 and visited six maps without a defeat, then [stopped at the generated L25 key](../Loop13-Shipping-Priest-20261217-05/PreservedFailure/Preservation.json). The original profile and earned saves are preserved; this is not a complete campaign.

[A rendered earned-entry replay](L25KeyAimRender01/FailureAcceptance.json) reproduces the pickup timeout: the available key is mounted at Z 156 while the review driver aims at its old fixed Z 146. Campaign pickup guidance now locates the available item and uses the existing source-opacity selection helper before ordinary E input. No production pickup rule, item, resource or enemy changed. [The corrected rendered replay](L25KeyAimRender02/PickupAcceptance.json) collects key 258, uses it at the original door and travels to L20. Original save hashes remain unchanged. The broader diagnostic chain was deliberately stopped after those objectives; no full-campaign claim is made.

Editor27 builds successfully, and [all 417 WAD regression tests](PickupSelectionRegression01/Results.json) pass. The regression-generated class lifecycle report is retained under the new test identity, with the older committed report preserved. An additional fresh Editor campaign is in progress as a preflight. Complete fresh Priest and Paladin Shipping campaigns on one coherent final payload are still required.

### Combined campaign review corrections

The additional Editor preflights exposed two more review-driver defects. The [Paladin failure snapshot](LogicalPaladin01ShippingRehearsal/FailurePreservation.json) has all three timed doors open, but the broad capsule assertion includes unrelated bodies. [Its actual saved Druid](LogicalPaladin01ShippingRehearsal/SavedProbeBlocker.json) overlaps the fixed probe volume; the report distinguishes saved proximity from an unrecorded live hit identity. The assertion now queries native level geometry while retaining all imported floors, ceilings, wall bands and line colliders. Ordinary creature collision is unchanged. [Physical collision tests](DoorGeometryRegression01/Results.json) cover a nearer Pawn, a closed/raised ceiling and a farther native wall, including continued Pawn blocking in ordinary sweeps.

The [Priest preflight](LogicalFresh03ShippingRehearsal/FailurePreservation.json) defeated Jugurtha but stopped at the Journal: that separate pickup path sent E immediately after turning the camera. It now waits for actual source-pixel selection. [The earned table-approach replay](L22JournalPixelRender02/JournalReturnAcceptance.json) collects Journal 957, completes the remaining route and turns it in at Town Hall, preserving the original saves. This continuation is not a fresh full campaign. Its initial replay guard incorrectly required a nonserialized observation counter; the corrected guard checks saved position, passage, quest and item state.

[The pickup audit](CampaignPickupAudit.md) applies the same camera-selection check to eight alternate Paladin supply and death-recovery paths, preserving normal E, counts, budgets and ownership checks. Editor30 builds successfully. [All 418 WAD tests](CombinedReviewRegression01/Results.json) pass with a complete queue and no native crash. These are verifier corrections, not enemy, resource or production collision changes. Fresh complete Shipping campaigns on the combined RC06 payload remain the acceptance goal.

### RC06 package and first two Shipping quests

[RC06 payload verification](RC06/PayloadVerification.json) passes all 33 files from source `9e496d00`. Its installer is 421,250,199 bytes, SHA-256 `849a21b15503229f7bc58c125b0dd4ea09e6902a2354c660c5562e281674a2f8`; native executable SHA-256 is `918f71f5171e48371cf1cb52549feab144d024ccac41f885455123c6c843ba88`. It remains uninstalled and unpublished.

[Fresh Shipping Priest06](../Loop13-Shipping-Priest-20261217-06/PreservedFailure/CampaignObserver.json) completed quests 0 and 1, including the Journal and church key fixes, then died during a legitimate quest 1 funding replay in L20. It visited eight unique maps over ten visits. The recovery driver correctly rejected its ground-only breadcrumb trail after the authored jump; no revival or reward was invented. The defeated-player guard produced no new failure save, explicitly recorded in the preservation manifest; the real earlier inside-switch checkpoint is retained.

[The rendered earned replay](L20RepeatReturnRender01/FailureAcceptance.json) also dies at action 103. It chases a retreating crossbow knight into overlapping fire, spends mana on healing, and receives a lethal 300-raw/294-resolved missile from Thing 133. This supports testing the existing L25 Confuse-and-walk policy for optional L20 knights, with ordinary combat for actual blockers. It does not justify changing enemy stats, supplies or the recovery safety guard. Full fresh Shipping acceptance remains open.

[The same-checkpoint tactical replay](L20RepeatReturnRender02/TacticsAcceptance.json) passes: 13 ordinary 100-mana Confuse casts, real melee against a blocking knight, the original pressure plate and actual L60 travel, with no defeat. All source saves hash unchanged. The review driver extends L25's existing policy to optional L20 knights and stops renewing an unnecessary chase after a knight retreats clear of the walk path. Enemy rules, resources, collision and the jump-recovery guard remain unchanged. Editor31 builds and [all 418 WAD regression tests](L20TacticsRegression01/Results.json) pass. A coherent RC07 package and fresh complete class campaigns are next; the bounded replay does not replace them.

[RC07 payload verification](RC07/PayloadVerification.json) passes all 33 files from source `652fd13f`. Its installer is 421,430,394 bytes, SHA-256 `5217237ca31c1a6c114ab32645f9ae2756edf9b75e44c77da29454da6c161e9b`; native executable SHA-256 is `8b966f4ab4e09062138076fd4ec4aecd8b599bc864f41520a1aaa527c2b883f9`. It remains uninstalled and unpublished. Fresh Priest07 is active on this payload and has completed the formerly failing L20 funding replay; final Priest and Paladin completion remains pending.

### L34 source-trigger timing and earned remainder preflight

Fresh Priest07 later stopped at L34's crusher retreat, with 11 unique maps/17 visits and four successful returns (quests 0, 1 and two legitimate quest 1 funding repeats). [The failed profile and observer](../Loop13-Shipping-Priest-20261217-07/PreservedFailure/CampaignObserver.json) remain preserved. A same-entry rendered run initially passed the entire map, so a production crusher defect is not established. Original S34 activity 2 closes sector 160 from 124 to 20 immediately over 20 source ticks; the old review's positional bait and overlapping “below 90/above 64” phase checks were unsafe.

[Both actual rendered bait/escape/crossing episodes](L34EntryRender03/CrusherComponentAcceptance.json) now pass with slow source-edge approaches, actual sector-entry detection, full capsule/floor clearance, minimum-height sampling during escape, a real minimum of 20 before reopening above 64, and protected crossing input. These input/controller checks change no source hazard, collision or health rule. The run later exposed a required Skeleton215 fight attempted through solid wall193; it is explicitly not a completed-map result.

[The focused earned return](L34ReturnRender02/RequiredFightAcceptance.json) passes after reaching the original gate corridor before that required fight. Both required kills remain, the occupied second jump follows the kill, and normal travel reaches L151. The return loader now selects the exact named checkpoint rather than the earlier corner checkpoint. Editor32 through Editor36 builds and [all 419 WAD regressions](CrusherRouteRegression01/Results.json) pass; source-input/module identities and earlier failed replays are retained.

[An independent earned remainder](EarnedQuest2Remainder01/EarnedQuest2Acceptance.json) completes L151/L152/L153 and the normal quest 2 turn-in for 150,000 XP/zero gold. This is not a fresh Shipping campaign. Exact existing prepared-chain modes are admitted by the isolated logical viewport while retaining their checkpoint/class/map and paid-supply guards, allowing later quests to be checked before the next final build.

[The earned quest 3 preflight](EarnedUndeadPreflight01/FailurePreservation.json) reaches L12 and lowers Exiguus to 815 HP, then walks onto the live return pad. The four consecutive activity200 teleports are authored behavior; no death or revival occurred. Walking-only pursuit from the entrance cannot reacquire the underground arena. Bot-only pad-aware navigation is the next correction; original scripts and the real teleporter remain unchanged. Complete fresh Shipping Priest and Paladin campaigns remain open.

### Exact raw-sector square footprint

[All 422 WAD tests](RawBoundaryRegression01/Results.json) pass after square-footprint refinement gained an exact original-edge fallback. The real saved L12 pad has empty repair arrays, and its original eight-edge boundary is verified. The recorded outside-center failing waypoint now intersects the pad footprint; nearby circle-only proximity remains excluded. Shared footprint code and tests are pushed in commit 5fa7cc78.

[The bounded replay](EarnedL12PadAvoidance02/ControlledStop.json) avoids the return teleport but later holds at an eight-unit riser with Exiguus still at 9,176 HP. It is a failed, controlled diagnostic and does not establish fight or campaign completion. Live pursuit navigation remains pending while current floor support is checked; final fresh Priest and Paladin Shipping acceptance remains open.

### Earned L12 and quest 3 return verified

[The final earned replay](EarnedL12PadAvoidance05/Quest3NativeWitness.json) defeats Exiguus, collects the real Orb, uses the original return activity only after the kill, and turns in quest 3 for 50 gold/zero XP. [Independent lineage validation](EarnedL12PadAvoidance05/EarnedQuest3Acceptance.json) ties the preserved Town2/prepared prefix to its exact L12 entry and newly produced Town3 save. The failed prefix remains failed, and its missing full transaction ledger is explicit. This is earned checkpoint evidence, not a fresh Shipping campaign. The portable audit code is [included](EarnedRemainderVerifier.py).

Generic foreground-target recursion formerly chased successive summoned skeletons before boss pursuit and overstated boss-focus time. The narrow live L12 Exiguus policy retains the required target while physical planning and normal weapon collision still account for all live summons. Exact raw-pad avoidance stays active until the real kill. Current-pose support accepts a fresh walkable native contact within normal grounded distance and step bounds, including the 0.25-unit diagonal riser proxy; it changes no actor position and grants no hypothetical support. All future path cells retain actual floor, capsule, step and headroom checks.

[All 425 WAD regressions](L12FinalRegression01/Results.json) pass, including the actual saved L12 geometry, supported/airborne/missing-floor controls, a colliding live-summon detour, exact raw boundaries and prior mechanics. Earlier failed fixtures, controlled stops and the genuine defeat are retained. The actual imported-geometry fixture explicitly completes mesh physics setup before its queries and uses the verified short diagonal rather than assuming an arbitrary longer line is traversable. Final fresh class campaigns remain open; quest 4 preflight follows the real new Town3 alias.

### Earned Temple return verified

[The actual L44 continuation](EarnedL44BossResume01/EarnedQuest4Acceptance.json) resumes the preserved failed crystal approach, defeats Elymas, collects his notes, completes the remaining original plate/gate/key route and receives 35 gold/200,000 XP at Town Hall. It writes a new Town4 alias. The prefix cleared L51/L52/L41 and remains explicitly failed at its earlier L44 obstruction; no full failed-prefix ledger is invented. The pinned [resume contract](EarnedL44BossResume01/ResumeContract.json) binds the exact real failure bytes.

The controller reuses actual capsule-checked pursuit around the unchanged solid Crystal Ball. An optional source-square minimum floor of 480 keeps the full footprint on the high arena; hypothetical floor, native step/headroom and collision checks remain active. Checked close turns use actual clamped input and braking drift instead of a redundant fixed 32-unit projection. The legacy L34 and no-path/airborne safety paths remain unchanged. The guarded resume starts at the existing labelled Elymas action and continues the full remaining route; it performs no placement or resource grants.

[All 426 WAD regressions](L44FinalRegression01/Results.json) pass. The actual geometry/scenery fixture asserts original crystal position, solidity, blocked direct approach, clear physical detour and real melee reach. Earlier failed/crashed fixture setups are preserved; corrections clone actual derived classes and restore exact authored transforms after actor-template composition. This closes earned Q4 preflight, not final fresh Shipping acceptance.

### Earned Lost City return verified

[The Q5 entry replay](EarnedLostCityEntryReplay01/EarnedQuest5Acceptance.json) completes L74/L73/L72 and the normal 75-gold/zero-XP return, creating Town5. The earlier paid prefix remains failed at L74; its exact entry bytes and Town4 lineage are pinned by [the contract](EarnedLostCityEntryReplay01/EntryContract.json). No failure-pose skip, placement or new resources are used.

L74 now follows the source north stair arch with a collinear mid-stair point that keeps each fixed-height corridor check under its own ceiling. L73 uses the wide east-to-west stair corridor around two solid wall ends, with existing precise arrival support; the original recovery-door target and cleared-exit guards remain. Its diagnostic finds the labelled door rather than relying on a shifted action index. Walls, scenery and movement permissions are unchanged.

[All 428 WAD regressions](LostCityFinalRegression01/Results.json) pass on Editor54. The two [actual copied geometry tests](LostCityStairsPhysical01/Results.json) validate supported capsule corridors plus arrival margins and recheck that original bad paths remain blocked. Source-only remaining-route warnings distinguish stateful gates/lifts and scenery already handled by normal detours; they are not asserted as new game defects. Final Destruction preflight follows the new actual Town5; fresh coherent Shipping campaigns remain open.

### Earned remainder completed through Destruction

[The final preflight](EarnedDestructionPreflight01/DestructionPreparation-journey.json) completes Q6 preparation, one real Andrew funding replay, 15 normal transactions and the actual 100-gold/350,000-XP return. It clears L32/L71/L70/L61/L40; existing measured scenery detours handle the L61 trees, and stateful lift/gate checks pass without source-rule changes. The real Town6 alias is archived.

[Independent aggregate acceptance](EarnedRemainder-Acceptance01.json) links exact protected Town2, L12, Town3, L44 failure, Town4, L74 entry, Town5 and Town6 bytes across the explicitly recorded native continuations. Failed prefixes remain failed with ledger limitations stated; the complete Q6 journey ledger is independently checked. All 428 WAD tests already pass on the final code; no runtime edits followed. This removes later-route preflight blockers. It does not replace a new coherent Shipping build and fresh Priest/Paladin campaigns.

### Paladin river mana preparation corrected

[Actual diagnostic telemetry](PaladinL301Progress01/StallWitness.json) reproduced the L301 entrance loop: two failed Wolf Speed casts left mana below the full 1,575 reserve. The old controller charged 25 mana for a rune, then reapplied the full reserve and cleared that paid rune without refund. The controller now requires only the remaining entry/cast cost, retains valid partial input, and uses one bounded regeneration/retry state. Source costs, failure rolls, regeneration and terrain are unchanged. Reporting is opt-in with `-WadReviewProgress`; it records actual controller/player state and may preserve a normal diagnostic save during a long unchanged action. Such a save is not a failure or automatic resume.

[The exact earned checkpoint replay](EarnedPaladinRiver01/Acceptance.json) regenerates normally, casts Wolf Speed, crosses the river, jumps from sector 16 to 47 and reaches the real L531 entrance with 1,733 health. The saved input hash and original aliases are protected. Its guarded endpoint precedes the legacy fixture teleport. [Five focused tests](WolfSpeedFocused01/Results.json) and [all 429 WAD regressions](WolfSpeedFinalRegression01/Results.json) pass on [Editor56](Editor56-SourceInputs.json), with no native crash. The incomplete RC08 attempts remain incomplete. RC10 now includes this verified correction; fresh runs for both classes remain required.

### Priest return supply strategy verified

Priest09 reached the real plate but died during return Walk 131 with depleted mana and no healing/cure supplies. Its final bridge health values are post-defeat resets, not evidence of revival. An [unchanged earned Journal replay](EarnedPriestJournalExit01/Acceptance.json) returned successfully, so no production rule defect or exact lethal actor is established by this failure. A [proposed cure backtrack](EarnedPriestJournalSupplies01/Failure.json) was tested and rejected after a blocking melee death; that Priest backtrack was removed.

The walkthrough now collects the original available Greater Healing potion, Thing 91, when a Journal-carrying Cleric reaches the existing return anchor without healing supplies. It rejoins that exact anchor. Free rim escape still skips optional pursuit; a physically blocking live body retains poison-specific emergency input priority before combat. Paladin's original pre-Journal supply path remains in place. No items are granted and no enemy, spell, collision or map rule changes.

[The earned replay](EarnedPriestJournalHealing01/Acceptance.json) verifies ordinary source-pixel pickup, rejoin, normal ten-gold turn-in and saved Town state. The potion remains owned in Town; this proves preparation and return behavior, not that the unused potion alone prevents the earlier defeat. [All 429 WAD tests](L22ExitSupplyRegression01/Results.json) pass on [Editor59](Editor59-SourceInputs.json), with no native crash. Fresh coherent Shipping acceptance remains open.

### L153 return interaction verified

Priest10 waited at return door 193 after a single E request. Its capsule remained east of the closed face, so an already-crossed shortcut would be invalid. Flying mode correctly prevented a grounded failure save; the actual L153 entrance alias remains available. Missing Key 8 is expected after the earlier successful unlock. No script relock or production door defect is established.

An [unchanged earned replay](EarnedL153Door193Baseline01/Acceptance.json) completed Q2. The return interaction now uses the existing bounded normal-E retry action, retaining the following 65-unit opening check and westward physical passage. [Editor60 replay](EarnedL153Door193Retry01/Acceptance.json) recorded two E requests, unlocked state/key count zero, gap 35.2 after opening began, then the original corridor and normal Town2 return for zero gold/150,000 XP. Both original and modified replays passed; this verifies retry behavior, not the exact cause of the earlier missed interaction. [All 429 WAD regressions](L153ReturnDoorRegression01/Results.json) pass on [Editor60](Editor60-SourceInputs.json). No door, key, flight, collision, enemy or resource rule changed. Fresh coherent class acceptance remains open.


### RC12 package verified; fresh Paladin L22 failure reproduced

[RC12 payload verification](RC12/PayloadVerification.json) passes all 33 packaged file hashes, exact file set and installer checksum. The installer is 421,307,181 bytes and remains uninstalled/unpublished. Source 22600b85 matches the verified Editor60 inputs.

Fresh Paladin03 passed L301 but failed L22 during the original pre-Journal cure detour; [the preserved failure](../Loop13-Shipping-Paladin-20261217-03/FailureSummary.json) remains unaccepted. The [actual earned approach replay](EarnedPaladinL22ApproachBaseline01/FailureSummary.json) collected Thing 93's cure normally and used its owned Greater Healing potion (1282 to 3410), then died to Thing 64 melee at the blocked return corner. The detour owns movement before the main route's physical-body combat handling. A scoped review-driver response to actual swept bodies is being tested. No source enemy, resource, collision or spell rules have changed. Both final fresh class campaigns remain open.


### Actual Paladin cure-detour body handling verified locally

The review controller now checks an actual swept living body and a clear 110-unit aim ray before responding on the early-return cure detour. An obstructing Jugurtha can receive the Paladin's owned Push through normal runes/input, sharing the eight-attempt cap and retaining the exact detour goal. Other actual bodies use existing normal combat handling; the existing leg timeout remains. No potion thresholds or production game rules changed.

[Editor61's rendered earned prefix](EarnedPaladinL22BodyPush01/IncompleteSummary.json) requested Push twice, recorded one real 300-mana cast, cleared the original obstruction, picked up the Journal and stayed alive. Nine subsequent Wolf Speed failures consumed the 12-minute wrapper bound; the tenth cast succeeded and the player reached point 124 before the wrapper stopped it. This prefix remains incomplete. [All 429 WAD regressions](L22BodyResponseRegression01/Results.json) pass on [Editor61](Editor61-SourceInputs.json). A separate actual Journal-to-Town rendered continuation is pending. An unsupported graphics-free pickup attempt remains failed and outside acceptance.


### Earned Paladin physical exit verified

The [earlier rendered Journal continuation](EarnedPaladinL22JournalReturn01/FailureSummary.json) used ten Wolf Speed attempts at its first preparation, then hit the shared twelve-attempt cap after two later cache failures. Cache preparation now has its own bounded twelve-attempt counter; all normal costs/probabilities and the regeneration policy remain. Its [actual grounded cache checkpoint](EarnedPaladinL22JournalReturn01/CacheAliasContract.json) contains HP1575/MP2582, XP52717, Journal and original collected healing/cure supplies.

[The first cache continuation](EarnedPaladinL22CacheReturn01/FailureSummary.json) passed the spell/plate but died during optional rest at return Walk135. The rest rule considered current enemy visibility, which did not prove safety from poison/projectiles already in flight. Once the real plate opens the exit, the controller now suppresses optional pursuit and rest through the remaining physical return. Actual swept-body response, owned emergency input, both return doors, captures and final exit remain; there are no required additional switches or kills in that remainder.

[Editor63's exact earned cache continuation](EarnedPaladinL22CacheReturn02/Acceptance.json) restores the actual saved vitals, completes normal rest/casts, crosses the plate and original doors, then returns the Journal for ten gold (wallet116 to1116 copper). Original save hashes remain unchanged and the actual Town0 alias is archived. This is an earned remainder, linked to explicitly failed/incomplete prefixes; it is not an uninterrupted fresh campaign. Final regression/build/fresh acceptance remains pending.

The final campaign verifier additionally binds the actual ObservedFinal save bytes to its embedded witness. [Two real prior successful observer saves](ObserverWitnessBinding-Audit.json) establish byte identity; Town6 remains separately hashed because native semantics permit bounded duration differences. No production gameplay source changes are part of this verification correction.


[All 429 final WAD regressions](L22OpenedExitRegression01/Results.json) pass with no native crash. Exact source/module hashes match Editor63 after the earned return, and both Editor and separate Shipping compilation succeed. These inputs are frozen for the next coherent RC13 candidate; final fresh campaigns remain required.


### RC13 installer complete; fresh Paladin campaign active

[RC13 payload verification](RC13/PayloadVerification.json) passes all 33 file hashes, exact file set and installer checksum. The full build/cook/archive passes from frozen source cc50b4d9; all 20,295 packages cooked. The installer is 421,353,010 bytes, SHA-256 3c2e1a798acd5d7e8282001e0df2820ba9fd1b59a358feb917285e812e829320. Shipping executable SHA-256 is 9f89b30386602b6767be775a6798eef446415579040e7c2b504481bf68258341. It remains uninstalled/unpublished.

Fresh Paladin04 is using this exact immutable package with native progress reporting and an explicit logical Engine viewport, without a rendered-frame claim. It has visited L30/L301/L531/L31/L22 without defeat and reached the L22 cache after the former cure-detour failure. It is still running, not accepted; Priest11 remains pending and must use the same payload.


### RC13 Paladin Q0 passed; L20 remains unaccepted

Fresh Paladin04 completed the original first quest. Its [preserved L20 failure](../Loop13-Shipping-Paladin-20261217-04/FailureSummary.json) records two defeats: the first had normal revival and completed dropped-inventory recovery, while the second changed-map state stopped the controller at Walk98. It visited seven distinct maps and remains failed, with original saves and full progress history archived.

Actual Q1 preparation paid 910 copper for food, two Greater Healing potions and one shield scroll; it left 206 copper. Those reserves were used before the first defeat. Rune5 is not offered by the original shop at this stage; a premature stock unlock would be invalid. The existing original Thing113 pickup detour is enabled after Walk99, one waypoint beyond the later failure. Optional ranged Knight pursuit can interrupt every pre-Rune5 walk. A narrow pursuit filter is being tested, retaining the existing actual capsule/melee blocker override and the unchanged physical source-pickup path.

Fresh Priest11 continues on unchanged RC13 and has completed quests 0/1 without defeat, followed by a legitimate funding replay. It is not yet complete. No fresh two-class acceptance is claimed.


### Earned L20 traversal and L60 funding return verified

Fresh [Priest11 remains failed](../Loop13-Shipping-Priest-20261217-11/FailureSummary.json): Q0/Q1 completed, then a funding replay died at the explicit L60 healing hold with insufficient mana. Original profiles and portable failure archives remain. Its entry had no remaining healing/mana supplies; legal reserves exist but the demonstrated hold would not itself consume them. No premature Rune5 shop access or reserve grants were added.

The [actual rested Paladin entrance replay](EarnedPaladinL20Entrance01/L20Segment-Observation.json) passes L20, collects original Thing 113's fifth rune through the existing physical detour and arrives in L60 without new defeat. Only optional pre-Rune5 Knight pursuit is filtered, using legacy look-source provenance; an actual swept/melee blocker still overrides that filter. The depleted old-return test remains failed. The successful L20 segment was archived, then the extra L60 baseline was deliberately stopped during entrance mana rest; it is not whole-chain acceptance.

After L60's actual five-statue crossing, the controller now takes the unchanged return passage instead of holding for two optional vital-reserve checks in the exposed corridor. All original puzzle, crossing, Rune 8/healing pickups, Necklace, exit mechanism and Town actions remain. The legacy L60 healing-failure diagnostic now finds the labelled physical return walk rather than falsely claiming the omitted healing threshold.

[The exact earned Priest L60 replay](EarnedPriestL60Exit01/Acceptance.json) completes the normal twenty-gold return: actual source purse 2966 to final 4966 copper, Priest alive at 1095 HP, XP 72978, and Necklace 958 consumed after the original pickup. [The provenance addendum](EarnedPriestL60Exit01/ProvenanceAddendum.json) distinguishes the protected source alias from its normal in-run Ready checkpoint resave; no independent prelaunch clone checksum was recorded for this older helper invocation. Future helper launches now record that checksum before starting.

[All 429 final WAD regressions](L20L60TraversalRegression01/Results.json) pass without native crash on the exact [Editor65 source/modules](Editor65-SourceInputs.json); both Editor and separate Shipping compilation succeed. These inputs are frozen for coherent RC14. Both fresh class campaigns must start again on that identical final payload.


### RC14 installer verified; new fresh class acceptance active

[RC14 payload verification](RC14/PayloadVerification.json) passes all 33 hashes, exact file set and installer checksum from frozen source 8e284257. Full cook/archive succeeded with 20,295 packages. Installer: 421,466,937 bytes, SHA-256 3db086916bdf41525e79c5444f6dc0c831ec77b81d4b0ee625b0ce8842579ecd. Shipping executable: 33cd42f87af021967a4b99ced8dda8efb7c517432ff2e92726e66215d5624c31. Uninstalled/unpublished.

Fresh Paladin05 is using this unchanged payload with the explicit logical Engine viewport and native progress reporting. It has reached L22's cache without defeat; this is ongoing, not acceptance. Fresh Priest12 must follow on the identical payload. Prior RC13 failed class profiles and scoped earned proofs stay distinct.


### RC14 fresh runs remain failed; paid reserve correction under test

[Paladin05](../Loop13-Shipping-Paladin-20261217-05/FailureSummary.json) collected Rune 5 and passed former L20 points 27/98, then died at OpenDoor 117 point 105. The last available heartbeat was point 100, HP 736/MP 410 and no health/shield reserves; a real file-sharing error made optional history collection incomplete. Door use-hit, opening height and exact lethal attacker were not recorded, so this is not labelled a missed E. [Priest12](../Loop13-Shipping-Priest-20261217-12/FailureSummary.json) passed the removed hold and died later on L60 return Walk 138 with depleted resources. Both original profiles/native failures are archived and unaccepted.

The next review controller buys source-tier-zero mana reserves through normal Store input: one pre-Rune 5 Paladin dose, two for Clerics with Rune 5. The full early Paladin basket costs 1060 copper against actual 1116; a Priest's two basic heals plus two mana doses cost 600. When healing lacks casting mana, normal owned healing/mana supplies can be readied and used before retrying the unchanged spell. Funding replays recheck Q1 stock while retaining their original target and measured deficit; unaffordable nested funding still stops. No prices, spell costs/probabilities, character stats or item grants change.

[Editor68 regressions](EarlyReserveRegression01/Results.json) pass all 429 tests, including missing/owned reserve accounting and actual-deficit progress after purchases/consumption. A paid original Town0-to-Andrew route is running; the actual Store has charged 1060 and left 56. Full route, coherent package and new fresh two-class acceptance remain pending.


### Paid reserves and earned L60 tactics verified; fresh pair pending

[Failed Andrew03](EarnedPaladinAndrewReserves03/DiagnosticSummary.json) paid the exact source Store prices (1060 copper from 1116), used its owned mana supply normally, acquired original Rune 5 and passed L20. It then died at L60 return point 138 to Knight 225's missile (300 raw, 294 resolved). The source audit confirms activity 202 heals, the statue sequence is minimal and the death sector is ordinary terrain. The full failed profile remains unaccepted.

[Earned Paladin L60 control](EarnedPaladinL60Control01/Acceptance.json) loads the actual immutable Andrew03 L60Ready alias and completes all source puzzle, crossing, pickup, relic and exit checks. Existing optional church-Knight Confuse/pass input now admits L60 while retaining actual measured body-blocker melee. Final Town save is alive at 1984 HP / 63936 XP; necklace 958 was picked up and consumed, and the normal 20-gold reward changes the purse 56 to 2056. The logical Engine viewport passes ownership, projection/mouse, noDraw, zeroRHI and cleanup; this is not rendered, whole-Q1 or fresh-campaign acceptance.

Other reviewed fixes buy affordable tier-zero mana reserves, use owned supplies when healing lacks mana, recheck stock before earned funding repeats and exclude cleared-cover recovery from continuous walking watchdogs. Normal input and source prices, probabilities, progression and actors remain unchanged. Both fresh final classes still require the same new immutable packaged payload.


### RC15 build and installer verified; fresh class pair active

[RC15 payload](RC15/PayloadVerification.json) verifies all 33 hashes, exact file set and installer checksum from source 1ca2f92a. Full cook/archive passes all 20,295 packages. Installer: 421,458,580 bytes, SHA-256 3e4a424317519bdebfada76fef105b2b8cb254c0baafb68b34aa92ac0f637947. Shipping executable: d9adfb7a0f46f81dfedfa8d90d8f2fd6d295418228c9f40215b861cf3c3c8b61. Uninstalled/unpublished. [Final regressions](L60ControlRegression01/Results.json) pass all 429 tests without a native crash. New Paladin06 is active; Priest13 must follow on the same immutable payload. Neither fresh class is accepted yet.


### RC15 fresh failures and source-bound earned corrections

[Paladin06](../Loop13-Shipping-Paladin-20261217-06/FailureSummary.json) completed Q0 and reached L60 without defeat, then stopped alive at optional Rune 7 preparation after sixteen cast inputs. Its source-eligible Lavawalk chance is 21 percent; individual roll outcomes were not exported. This is not a crash, accepted campaign or proven sequence of sixteen fizzle outcomes. [Priest13](../Loop13-Shipping-Priest-20261217-13/FailureSummary.json) completed quests 0-3, including legitimate paid funding repeats, and reached 20 unique maps without defeat. It stopped alive 6.11 units from an L52 waypoint; source current exactly matched the residual movement input. Original profiles and native failures remain preserved.

[Earned L60 deferred continuation](EarnedPaladinL60Deferred01/Acceptance.json) restores the actual Paladin failure checkpoint and resumes only the original physical return Walk. It completes all main quest checks and normal Town turn-in alive at 2671 HP, XP 62563, purse 56 to 2056, with Rune 7 still missing. Its exact consumed Editor73 source is hash-bound separately. The native guarded resume log proves the branch; the unrelated gate report was absent and no numeric counter or new sixteen-cast claim is fabricated.

[Earned L52 leg](EarnedPriestL52Current01/L52ScopedAcceptance.json) restores the actual Priest L52 entrance and passes the three source plates, both gate knights, timed crossing and old stall through normal bounded input that counters measured current. Arrival and runtime physics remain unchanged. The actual alive L41 entry retains archived L52 gate 94 reset to [0,0]. The continuation then completed L41 but stopped at L44 mana recovery while optional Frost renewal consumed progress; whole-Q4 acceptance remains false. Safe-cover recovery is now being extended from Paladin-only admission to both Cleric classes, retaining all measured hazard/support/enemy/bolt guards. New full regressions, package and fresh class pair remain outstanding.


### Final controller inputs verified before RC16

[Final regressions](OptionalCurrentCoverRegression01/Results.json) pass all 429 tests without a native crash on exact Editor76 source inputs; Editor and Shipping compile. [Earned L44 cover recovery](EarnedPriestL44Cover01/Acceptance.json) completes normal Q4 turn-in from the actual L44 entry: notes consumed, purse 2366 to 5866 (+3500), handoff XP 347007 to final 547007 (+200000), alive at 4163 HP. The direct pre-ward rest timeline was not sampled and is explicitly qualified; required source control flow and actual saves are bound.

[Owned Rune 7 revisit](EarnedPriestL60OwnedRune01/Acceptance.json) records one skipped optional-room revisit, zero deferrals, no new Rune 7 pickup or Lavawalk attempt, all original main objectives and normal Town return. Rune ownership is retained; purse 4516 to 6516, alive at 2303 HP. Both are earned remainders, not whole-Q4, whole-Q1 or fresh-campaign acceptance. RC16 packaging and both fresh final classes remain required.


### RC16 installer verified; fresh pair active

[RC16 verification](RC16/PayloadVerification.json) passes all 33 hashes, exact file set and installer checksum from frozen source d36429dd. Full build/cook/archive passes all 20,295 packages. Installer: 421,452,178 bytes, SHA-256 3047d6c80b47d6e35bf54f35ea55a4ed6c27c7ac44b81fd4ab069bd93f689cdc. Executable: 915140e7ed4194f581ff7bef00a873070802934efb1e12564d5e50993b054d79. Uninstalled/unpublished. Fresh Paladin07 is active; Priest14 must follow on this same immutable payload. Neither final class is accepted yet.


### December 24: L73 expiry/door correction and preview disposition

[Earned L73 continuation](EarnedPaladinL73Expiry03/Acceptance.json) independently passes the actual AllPotions checkpoint through flight expiry, measured creature clearance at door 18, original remaining gates and L72, original item 918 pickup/consumption and normal Q5 turn-in. Purse 1046 to 8546, final HP 4914. Admission of source creature 203 uses the actual capsule sweep and visible melee ray; ordinary combat clears the obstruction without assuming a kill or skipping the unchanged approach/door checks. This is an earned remainder, not a new fresh campaign. [Attempt01](EarnedPaladinL73Expiry01/FailureSummary.json) and [Attempt02](EarnedPaladinL73Expiry02/FailureSummary.json) remain failed at the later door. Their copied old L60 progress alias is excluded from current L73 actor evidence.

[Regressions](FlightExpiryDoorRegression01/Results.json) pass all 429 tests with no native crash on exact Editor79 inputs; Editor and Shipping compile. [Preview resource approval](../SinglePlayer-20261224/MissingResourceDisposition-PreviewApproval.json) records the user's retention decision for all 16 unavailable originals without marking them recovered. Final fresh campaigns/reloads, installer verification and human play/listening/primary-upgrade review remain separate gates.
