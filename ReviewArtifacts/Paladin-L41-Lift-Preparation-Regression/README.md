# L41 lift preparation: fresh failure and staged diagnostics

Fresh attempt 06 completed four distinct quests plus two Andrew funding replays, then died at L41's timed lift. All seven original Orange Wizard generators spawned. Generator 2's missile dealt 1000 raw / 1225 resolved damage. The existing unsupported-recovery guard stopped the attempt; Temple did not complete. The compact fresh 06 summary/events preserved here make no native spell or balance bug claim.

Probe 96 restored fresh 06's actual L41 entrance checkpoint. It reached the pre-ambush approach with HP 2973/4850, MP 1377/4660 and 47.15 seconds of Frost remaining. The actual approach checkpoint was saved. Mandatory preparation then stopped because measured safe support/cover was not established. This was a failed readiness check, not a successful lift crossing.

Probe 97 restored that actual approach checkpoint. It identified the reason for unsafe cover: acquired visible Creature Thing 277 was in attack range. HP and MP were unchanged. It also normally re-saved the approach alias immediately after restoration, reducing Frost time to 47.13 seconds. Thus its current save hash differs from probe 96's source; the original launch-time copied hash is unavailable. Both present hashes and the re-save events are recorded rather than claiming a byte-identical bridge.

Probe 98 restored probe 97's current saved approach unchanged. Its ordinary melee chase crossed the original portal into sector 263. The player remained near (1365.71, 3722.35, 139.15), targeting a Blue Wizard near (5340.18, 764.58, 45.20), approximately 4954 units away, with aim blocked by native BoxComponent_1019. Root interrupted this probe after observing the behavior. It was not a self-completed run or successful preparation test.

Each probe has a separate verbatim invocation, source/module provenance, selected events and current checkpoint hashes. Fresh 06 to probe 96 and probe 97 to probe 98 match byte for byte; the probe 97 re-save exception is explicit. Fresh 06's original invocation, process, preparation and typed-state files remain unchanged; only its compact summary/events are copied here. No native health, mana, enemy or puzzle state was supplied by this evidence collection.

These are staged diagnostics after a failed fresh run. No Temple completion, full fresh campaign, final reload or probe 99 result is claimed. No C++, PLAN or LOG files were edited.

## Probe 99: interrupted exposed recovery

Probe 99 restored the earned approach and attempted preparation in place rather than chasing across the portal. It began with HP 2973/4850, MP 1377/4660 and 47.12 seconds of Frost remaining. The log records eleven actual Greater Healing potion 801 uses and three actual Healing potion 800 uses. No mana scroll 362 use, player spell cast, Frost cast or Rejuvenate cast was logged during this probe. The last logged healing raised HP 3630 to 4630. These were consumed owned native supplies, not granted health.

Root interrupted the run after this excessive exposed healing. It did not finish lift preparation or turn in the Temple objective. Probe 99 has separate invocation, events and verification, including the normal re-save of its approach alias and both current hashes. No claim of matching original copied bytes is made after that re-save.

The next proposed retry-policy threshold is 1050 for the existing 1000-mana Frost spell, retaining the 1575 default for Lavawalk and the existing 16-attempt / 1800-second bounds. This report does not claim that policy, updated test assertions or probe 100 have passed; no native spell-cost change is asserted.

## Probe 100: one failed Frost attempt, then interrupted healing

Probe 100 used the configurable 1050 readiness threshold for the existing 1000-mana Frost spell. It made one actual mandatory Frost attempt with MP 1302; the attempt failed and no successful Frost cast was logged. Full-mana recovery then kept the exposed character consuming owned healing. Actual log counts are eleven Greater Healing potion 801 uses and six Healing potion 800 uses, with no mana scroll 362 use. The final healing event raised HP 3440 to 4440. Root interrupted the run; no preparation, lift or Temple completion occurred.

All 294 WAD tests passed on this candidate, with a zero exit status recorded. The preserved automation summary applies to the configurable retry threshold and candidate before the subsequent retreat-controller change. It does not establish that probe 101 or its retreat passed. The 1575 Lavawalk default and retry watchdogs remain unchanged; no native Frost mana-cost change is claimed.

Probe 101 is separate ongoing work: an ordinary retreat toward the prior landing at (5297, -393), followed by preparation. This report makes no safe-cover claim for that straight corridor and no result claim for probe 101.

## Probe 101: L41 milestone passed, later L44 death

Probe 101 normally walked back toward the original landing, reaching (5296.99, -385.59, 29.00), where the runtime measured safe rest. An owned Greater Healing potion raised HP 2514 to 4850. One ordinary Frost cast cost the original 1000 mana; readiness was verified with 59.95 seconds of Frost, HP 4850/4850 and MP 374/4660. The actual ready checkpoint was saved. All seven original Orange Wizard generators then released, and the character passed the lift and reached the actual L44 arrival at 16:49:10.844 UTC. The ready and L44 arrival save hashes are recorded.

The full probe did not complete Temple. At L44 point 25, the player at Z 525.15 kept targeting an Electric Skeleton at Z 53.45, about 471.7 units below despite only 80.5 units of horizontal separation. Aim hit the intervening Sector_002_Floor and the skeleton remained at HP 3000. Elymas's missile killed the player for 1000 raw / 1225 resolved damage at 16:49:52.129. The generic lost-player/travel-state error followed that actual death. This is a passed L41 preparation/lift milestone followed by a failed L44 encounter, not Temple completion or a finished Paladin task.

Probe 101 has its own invocation, selected events and typed verification, including original module provenance and actual L44 arrival checkpoint hash. Probe 102 remains a separate pending full L41 replay; no result is claimed here. No fresh campaign or final-save reload success is claimed.

## Probe 102: full L41-to-Town Temple continuation passed

Probe 102 restored fresh 06's actual L41 entrance checkpoint byte for byte. It traversed the full L41 approach, verified readiness with 59.95 seconds of Frost, full HP 4850 and one ordinary preparation cast, passed all seven original generated wizards and the timed lift, then reached L44. It completed L44 combat and return and turned in the Temple objective for 35 gold and 200,000 XP at 16:52:16.803 UTC. The final Paladin is level 7 with 575,929 XP. The process exited normally.

Its separate invocation, events and typed verification preserve the tested module/sourceDiff provenance, matching original/copy L41 entrance hashes and final Town 4 save hash. Existing probe records are not rewritten. Probe 101's later L44 death remains a real failed run on the same candidate; probe 102's success does not establish that the known low-guard targeting case is fixed.

This validates a staged full L41 approach/lift and L44 return, not replay of L51/L52 or empty-profile full-campaign completion. The Paladin task and final independent reload remain incomplete.
