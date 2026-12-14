# L44 key plinth: flight and grounded crossings verified separately

Both probes restored fresh 09's exact L44 arrival checkpoint. Separate verbatim invocations, tested module/source provenance and matching source/copy hashes are preserved. Fresh 09's original Flying-mode stall remains documented separately; no source checkpoint bytes were changed.

Probe 109 used the 64/80/64 height markers with actual flight active and movement mode 5 at all three key markers. It collected original Key 3, completed the return and received 35 gold and 200,000 XP at Town Hall at 18:40:18.607 UTC. Its final Town 4 save hash is recorded.

Probe 110 waited for natural potion expiry using ordinary stop/Space-release input, with no effect or position mutation. It crossed the same plinth with actual flight 0 and walking mode 1, collected Key 3, waited until gate 68 was observed closed and crossed it normally. Those specific grounded milestones passed.

The full expired-flight probe nevertheless failed later at grounded fallback step 60 near (203.769, 2546.073, 29.150). Its actual swept blocker was NativeWadGuardian_19's CollisionCylinder, centered near (228.59, 2549.93, 28.65), not a diagnosed terrain step. The living player timed out before Temple turn-in. This partial success must not be represented as a whole-route pass.

The proposed follow-up adds normal stationary melee against an actual swept blocker in the existing grounded fallback; that change and probes 111/112 are not verified by this report. No fresh full-campaign or independent reload result is claimed. No code, PLAN, LOG or application state was changed during evidence collection.

## Probes 111 and 112: blocker-only change was insufficient

Probe 112 again completed the active-flight route and original Temple turn-in for 35 gold and 200,000 XP at 18:44:38.544 UTC. Its key markers recorded actual flight 1 and movement mode 5. Its separate final Town 4 save hash and source checkpoint bridge are recorded.

Probe 111 again passed natural expiry, grounded key-plinth crossing, Key 3 pickup and the observed closed gate 68 crossing. It then stopped alive at the same step 60 near (203.769, 2546.073), with the same actual swept Guardian 19 capsule. No new grounded-blocker combat event occurred.

The source audit explains why the blocker-only patch did not run: the Fly goal (384, 2790) lies over source floor -80 while the current sector floor is 0. Marker Z 69 minus capsule half-height 27 implies a standing foot height of 42, which differs from target floor -80 by 122 units. The fallback requires at most 44, so it rejects the marker/floor mismatch before inspecting a creature. The final sweep alone had identified a real guardian, but clearing that guardian was not sufficient to make this unsuitable grounded marker valid. Native step physics and terrain predicates remain unchanged.

A same-floor route around the pit is subsequent work, not a result claimed here. Probes 109/110 remain unchanged; probes 111/112 have separate invocations, events and verification. No fresh campaign or independent reload success is claimed.

## Later candidate validation

The later earned-reserve candidate completed all 294 tests successfully, reached queue-empty completion with exit status 0, and built both Editor and staged package successfully. Probe 116 exercised the actual L52 rest-defense branch and completed Temple; probe 115 separately passed forced natural expiry, grounded Key 3 retrieval, an observed closed gate 68 and a renewed pit crossing using its last genuinely carried flight potion.

Detailed validation, source/module provenance and save hashes are in ../Paladin-L44-Earned-Flight-Reserve-Regression/. This does not retroactively turn any earlier failed probe into a pass, relax terrain/physics checks or prove fresh campaign completion. Remainder run 118 is a separate ongoing earned continuation.
