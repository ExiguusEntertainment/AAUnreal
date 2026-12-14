# Failed L31 return probe84: steering alone was insufficient

Probe84 restored the actual fresh02 L31 failure checkpoint and attempted only normal WalkTo movement toward the original recorded anchor, without actor placement, resource grants or puzzle changes. The tiny grounded steering change did not reach that anchor within ten simulated seconds; the probe failed and exited normally.

The diagnostic sweep identified NativeWadGuardian_2's CollisionCylinder only 0.1001 units along the capsule path, without initial overlap. Player position was approximately (2919.032, -91.523, 29.150), with zero velocity; W/A/S/D were all released at this diagnostic instant. The recorded anchor was (2926.757, -97.012), about 9.48 units away. This establishes a guardian capsule as the physical obstruction in this probe. It does not establish that actor's health, source type or attack eligibility; those require the subsequent diagnostic and are intentionally unknown here.

Probe84-Invocation.json is copied verbatim and identifies source 446368e1 plus the working-tree controller change and tested module hash. Verification.json records the original/copied checkpoint and invocation hashes. Probe84-Events.txt preserves the original diagnostic and failed timeout.

Probe84 alone makes no campaign completion, final-save reload or subsequent probe success claim. Fresh02's original evidence remains unchanged.

## Probe85: focused ordinary-combat regression passed

Probe85 restored the same original fresh02 failure checkpoint and called the ordinary named-quest combat helper. Its initial diagnostic identified the actual obstructing actor as a visible, unacquired Druid (source 1019), HP 2000, with its capsule only 0.1001 units along the return sweep. The player began at HP 935 / MP 2870 with no poison. Normal longsword 204 melee killed the Druid, then movement reached the original anchor within the existing eight-unit tolerance after 7.917 simulated seconds.

Probe85-Invocation.json, Probe85-Events.txt and Probe85-Verification.json preserve the separate successful diagnostic and matching checkpoint bridge hashes. Probe84's failed invocation, events and Verification.json remain unchanged. This proves the focused physical-blocker correction; it does not prove fresh campaign completion or final-save reload.
