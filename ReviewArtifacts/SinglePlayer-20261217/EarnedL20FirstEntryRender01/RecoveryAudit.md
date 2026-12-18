# RC08 Priest08: L20 recovery refusal

Read-only analysis. No source, profiles, native processes or builds were changed.

## Actual evidence

`Saved/Loop13-Shipping-Priest-20261217-08ShippingRehearsalProfile/Saved/ShippingRehearsal.json` records failure at L20 driver point 46, position `(-1251.283499,2701.184699,21.144826)`, XP 55,520. The continuous observer records the first defeat of quest 1/run 1/map 20, with wallet 0, bank 0 and no witnessed revival. Its map history is L30/L301/L531/L31/L22/L25/L20; quest 0 completed normally for 10 gold. The observer's last persisted retry block still has zero events, so it is not a completed recovery witness. The refusal report itself is authoritative about why the controller stopped; it does not identify the earlier breadcrumb invalidation frame.

Point 46 is an ordinary `Walk(-1304,2704)` after `Walk(-1256,2704)`. It precedes the authored return jump. There is no explicit Jump or Fly action in this L20 prefix. The positive health shown in the final bridge report does not establish a witnessed revival; the independent observer says `revived=false`.

## Exact refusal path

- `NativeWadGameplayReview.cpp:19475`, `TickCampaignRecovery`, resets its in-memory path on actual world changes and captures the pending action/new dropped actors on the first defeated frame.
- At lines 19705–19709 the recorder permanently clears `bRetryGroundPath` after **any** nongrounded frame following a recorded ground sample, an XY gap over 96, or trail capacity exhaustion. Only grounded positions are recorded. There is no L20-specific supported-map allowlist.
- At line 19505 `Supported` requires that flag and a nonempty trail. The value is passed into `NativeWadCampaignRetry::FPolicy::Tick`.
- `NativeWadCampaignRetry.cpp`, `FPolicy::Tick`, first records the real defeat/ownership event and applies defeat/no-progress limits, then refuses if `bRecoverySupported` is false. It has not sent its normal Space request at this point. This is an honest missing navigation proof, not proof that the game has no legal recovery route.
- Existing normal recovery starts only after production Space revival reaches the actual recorded entrance (GameplayReview 19519–19530). It then uses bounded survival/rest, actual breadcrumbs, physically bound imported-door reopening, source-pixel E pickup, exact object/ammo/accessory ownership checks and normal equipment restoration. `NativeWadRecoveryTrailReview::Plan` rejects flight and nongrounded replay, changed worlds, large movement gaps and unsupported/blocked floor/headroom corridors. `MarkRecoveryComplete` retains the pending objective and ownership.

## Smallest legitimate support proposal

Do not whitelist L20 or force `Supported=true`. Before expanding recovery across authored jumps, handle an ordinary short stair-edge fall conservatively:

1. Retain the last grounded breadcrumb while observing a bounded airborne interval, and record its mode, actual positions, time and maximum displacement. Explicit flight/teleport-size movement and death before a verified landing remain unsupported.
2. On an ordinary grounded landing, prove the connection against the real unchanged level with the existing native capsule/source-floor/step/headroom ground-segment checks. A query from the actual landed actor back toward the prior ground point can establish the same collision corridor without moving the actor; check vertical displacement and symmetric step limits explicitly. Retain the original actor pose, actual breadcrumb order and source door history.
3. Admit only a physically supported ordinary walking connection. A real hole/jump arc, excessive drop, missing floor, low headroom, obstructed segment, >96 XY gap, active flight or unlanded interval stays unsupported. Existing replay planning must continue to revalidate the changed map rather than assume a once-valid route remains open.
4. Write the **first** invalidation reason and pose/mode/delta to an immediate review JSON report, including the active map/action and whether source flight/jump was active. The present Shipping evidence cannot distinguish a one-frame native stair fall from a larger interruption; adding that observable fact avoids another blind full campaign attempt.

Meaningful focused regressions: actual native short downward stair traversal/landing remains recoverable; a source gap that requires jumping does not; large drops/teleports, flight, airborne death, removed floor and low headroom remain refused. Then verify a real entrance→drops recovery through normal Space/E and exact ownership in an isolated earned L20 diagnostic. A save clone does not recover the already-ended continuous run's transient breadcrumbs and must not be represented as the same successful fresh attempt.

## L20 changed-world risk to verify before claiming support

The prefix already passes the timed switch entrance at sector 18. `NativeWadRecoveryDoorReview` tracks and reopens **only** imported `Level.GetDoors()` entries, binding actual capsule contact and the normal E view to a previously crossed door. It does not generically replay source-script switch sequences. Confirm whether sector 18 is in that imported door set; if it is script-only, the recovery controller needs a bounded recorded normal outside-switch action at the actual `(-800,2279,38)` approach, followed by observed gate opening, rather than setting the sector or replaying puzzle state directly. The same principle applies to later changed floors and the real return jump. No such scripted-gate support is claimed by this audit.

The existing two-minute wall-clock recovery bound, live source enemies, limited post-death equipment, and exact original ownership requirements remain practical constraints. They should fail honestly if normal survival/drop collection cannot complete; none justifies grants, actor relocation, puzzle resets or silently skipping objects.

## Follow-up: rendered entry diagnostic and clock audit

Root's `EarnedL20FirstEntryRender01` subsequently passed the entire L20 route and reached L60 with unchanged source. It is an isolated earned-entry continuation, not a recreation of every earlier frame in the failed fresh Shipping run. Around the failed fresh run's region, its log shows optional Knight132 Confuse at point45 with HP1963/MP3436 then MP3336, imported activity7 launching original piercing script missile888 from `(-1472,2660,20)`, and later normal Rejuvenate healing1691→2191. This establishes the local live trap context; it does not identify the original Shipping lethal hit or prove that renderer choice fixed it.

The suggested real-time input throttle mechanism was not found in the critical L20 path:

- `Press` (GameplayReview3178) immediately queues `IE_Pressed` and stores `HeldKey`; `TickCampaign`10545 releases that key at its next invocation, without a `FPlatformTime` delay.
- Rune entry in `CastCampaignRejuvenate`8089–8141 advances through normal4/5/right-mouse key events based on actual rune state and owned mana, not a real-time wait. `ReadyCampaignItem`8257 uses synchronous production binding/HUD operations; its NullRHI versus rendered UI branch differs, but neither includes a real-time pause.
- Confuse cooldowns, combat sampling, pickups, door retries, source scripts, normal action timing and L20 healing use `World.GetTimeSeconds()`. `TickCampaign`11757 explicitly uses world time for its action clock.
- Real time is used for the outer campaign watchdog, frame-hitch reporting and the separately bounded defeat/recovery policy. Those are real limits, but no inspected normal L20 heal/rune/key path waits a fixed real-time interval while the simulation runs unchecked.

Therefore the current evidence does **not** justify a clock fix or a claim that NullRHI failed because input healing pauses use wall time. A rendered fresh acceptance run is useful direct coverage of the actual player presentation/input path, but should be described as another preserved attempt, not as proof of this unestablished mechanism. Establish a causal rendering/timing difference only with matched state/seed/actor histories and per-input simulation-frame observations; do not alter gameplay or weaken the unsupported-recovery guard on this basis.

Source-only map audit also confirmed sector18 is script-only, not an imported DoorMarker1500 sector. Original activity4 opens it to112 over240ticks, delays450, closes to-16 over240, then delays240/re-enables; the inside activity6 opens it permanently over210ticks. The existing imported-door helper cannot recover that switch entrance by itself. No complete L20 entrance/drop recovery is claimed.

## Later source finding: an actual 88-unit walk-off drop

`L20-Pre46-Walk-Chords-SourceAudit.json` identifies a concrete ordinary pre-death route drop: Walk30 `(-832,2104)` to Walk31 `(-800,2240)` crosses center-floor80→-8 near `(-815,2176.1)`, an 88-unit descent into sector102. It occurs before point46 and before any explicit Jump. This is a plausible direct reason for the recorder's permanent airborne invalidation; without the missing first-invalidation diagnostic it remains a source-backed explanation, not the exact witnessed runtime invalidation frame.

The earlier short-stair validation proposal is insufficient for this complete L20 path: 88 exceeds the native step bound. The smallest honest L20 extension would therefore need two bounded review actions, not a boolean exception: (a) record actual no-flight/no-jump walk-off takeoff and landing, then replay the descent through ordinary walking plus native gravity, validating the physical destination/landing and retaining failure on blocked/divergent/unlanded motion; (b) normally reoperate the already-used outside source switch for timed gate18 when actual recovery collision requires it, observing the real gate response. Preserve exact source floor/actor state, death/drop ownership, enemy behavior and pending objective. A successful descent is not permission to step upward88 or skip unsupported breadcrumbs. Both need meaningful actual movement/drop-pickup regression before the route can be attested.

Until that bounded work is implemented and proved, retaining the unsupported-recovery refusal is correct. The rendered entry success and ordinary survival improvements are separate tactical evidence; they do not close this missing normal recovery route.
