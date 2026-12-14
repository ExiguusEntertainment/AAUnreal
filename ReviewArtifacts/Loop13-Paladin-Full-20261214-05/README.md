# Fresh packaged Paladin attempt 05: four quests complete, Temple return blocked

This single empty-profile attempt used frozen source dbf5f1e8 and the packaged executable/archive hashes in the unchanged Invocation.json. It completed four distinct quests: Journal, Andrew, Elmore and Undead (quest IDs 0-3). Two additional successful Andrew funding replays brought the total to six successful returns. Those replays are not extra distinct quests. The typed state records original objective ownership/consumption and rewards for each completed return.

L31's startup lift, normal recovery and combat retrace passed. The corrected L12 return also passed in the actual continuous run: Orb pickup began a 242-sample retrace, then the checked capsule-corridor/step-height rejoin safely handled the remaining 157 samples. The Undead Orb was turned in at 15:17:30.533 UTC.

Temple progressed through L51, L52 and L41 into L44. Ordinary combat defeated Elymas at 15:21:04.084; Notes 380 were collected, and Key 3 ownership was verified. These are field milestones, not a completed Temple quest: no Temple Town Hall turn-in occurred.

The living, flying player stalled on L44 return Fly step 58 near (-330.251, 2906.291, 53.800), aiming toward (-328, 2808, 64). The final sweep hit BoxComponent_2147444149 on the native level at the closed barrier near Y2896, with zero velocity. Its bounds are recorded in Verification.json. This evidence does not independently establish the exact source door identity. The normal settled-player checkpoint guard refused a failure save while flying, and no bypass was used. The process stopped at 15:21:09.479 and exited normally.

Events.txt preserves route milestones, the successful L12 rejoin, actual Elymas/Notes/Key pickups and the final barrier timeout. Verification.json records original invocation, process, preparation and typed-state hashes; those files remain unchanged. The schema 3 state remains passed=false and complete=false with an empty error field, so the terminal error is recorded separately from the log.

No fifth distinct quest, full fresh-campaign completion or final-save reload is claimed. Staged earned Temple successes remain separate from this failed continuous attempt.
