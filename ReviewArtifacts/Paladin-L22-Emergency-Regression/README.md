# L22 emergency-healing regression: combat and separate exit passed

Probe 89 restored the exact fresh 04 pre-Jugurtha approach save. The already-owned Greater Healing potion 801 was used through normal input during active combat, raising HP 1087 to 3410 at 14:37:40.683 UTC. The character defeated actual Jugurtha, collected Journal 957 and saved the real Journal encounter state. This directly validates the emergency-healing fix against fresh 04's reserved-potion failure.

Probe 89 then stopped before the exit after twelve ordinary owned Wolf Speed attempts failed. That bounded spell outcome does not prove a native spell bug; spell rules were not changed. Probe 89 did not return the Journal to Town Hall and remains a failed whole-route diagnostic despite its successful combat/pickup milestone.

Probe 90 separately loaded probe 89's actual saved Journal checkpoint using the same tested module. Its first Wolf Speed attempt succeeded. It completed the ordinary exit route and turned the Journal in for 10 gold at 14:45:23.299 UTC, finishing as class 8, level 3, with 63,043 XP and 1,005 copper. The final Town save hash is recorded. This is a successful staged Journal-to-Town continuation, not a continuous boss-to-exit proof.

Both invocations are preserved verbatim, with matching original/copy save hashes for the fresh 04 approach to probe 89 and probe 89's Journal save to probe 90. Source d7a21834 plus the working-tree controller and shared tested module provenance remain explicit. Probe 89's failed attempt events remain unchanged; probe 90 has its own separate event file.

All 294 WAD tests completed with zero test failures and exit code 0. The updated package also completed BuildCookRun successfully with exit code 0. Those build/test results remain distinct from fresh campaign completion. No fresh full-campaign or final-save reload success is claimed, and fresh 04's original failed evidence remains unchanged.
