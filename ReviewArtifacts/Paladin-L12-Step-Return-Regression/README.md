# L12 return diagnostics: one failed combat replay, one passed walking leg

Probe 86 restored fresh attempt 03's original L12 arrival checkpoint and replayed the encounter. It defeated Exiguus, then died to the actual Exiguus Summon 7's 294-damage melee hit before a successful Orb return. It did not reproduce fresh attempt 03's historical return timeout and is not presented as a successful encounter/return proof.

Probe 87 restored fresh attempt 03's original post-Orb failure checkpoint and attempted an ordinary direct walking leg to the full stair approach anchor (-3520, 3600). The initial capsule sweep hit native BoxComponent_100 at Z = -584 while the player was supported over floor -600. Normal walking stepped up the 16-unit rise and reached approximately (-3518.18, 3600.40, -554.85) after 0.683 simulated seconds, about 1.86 units from the goal. No actor placement, resource grants or puzzle changes were used.

Probe 87's shared success log says within 8 units, but the actual L12 source call uses a strict 2.0-unit WalkTo tolerance. The unchanged log and conservative final distance are preserved; this evidence claims only the actual passed direct leg. It does not identify fresh attempt 03's unlogged historical tiny target or prove that target's obstruction cause. Probe 87 alone does not validate the new full return helper or a complete Town Hall return.

Both invocation files are preserved verbatim with distinct tested module hashes and working-tree provenance. Verification.json records matching original/copy checkpoint hashes for the two different source checkpoints. Selected events keep probe 86's actual death distinct from probe 87's passed step. Fresh campaign completion and final-save reload remain unverified.

## Probe 88: staged full L12 return passed

Probe 88 restored the exact original fresh attempt 03 post-Orb failure checkpoint, with Orb 955 already owned and the original world unchanged. The geometry guard selected the full approach anchor (-3520, 3600) after checking step-height ground samples and the full capsule corridor above the highest allowed step. The initial trace still identified BoxComponent_100's riser; ordinary movement performed the step. The run then used the original return anchors and chamber portal and completed Town Hall's quest 3 turn-in at 14:20:58.357 UTC for 50 gold and zero experience, consuming the Orb. The fifty-owner summon pool was checked: one released, all remaining owners valid.

Probe 88 has its own unchanged invocation, matched original/copy checkpoint hashes, final Town 3 save hash, and selected events. This is a successful staged return from an already-owned Orb, not a repeated boss fight or an empty-profile campaign. It does not identify fresh attempt 03's unlogged tiny return target or establish that historical target's exact obstruction. Probe 86 and probe 87 records remain unchanged.

The associated automation log completed all 294 tests with zero test failures and exit-file code 0; the summary and original exit file are preserved. No packaged fresh-campaign or final-save reload success is claimed.
