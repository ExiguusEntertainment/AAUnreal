# Fresh packaged Paladin attempt 03: failed after collecting the L12 Orb

This single empty-profile attempt used source a2eebd3f and the packaged executable/archive hashes in the unchanged Invocation.json. It completed three distinct quests: Journal, Andrew and Elmore. Two additional successful Andrew funding replays brought the total to five successful quest returns. The typed state records each objective being owned before return and consumed afterward, with the original rewards. It did not complete the Undead turn-in, full campaign or final-save reload.

The previous L31 regressions were passed in this run: the original lift timing was observed during normal defeat recovery, inventory/equipment were recovered, and the route progressed through L22 and the later quests. At L12, one actual Electric Skeleton summon was released; Exiguus was defeated through ordinary combat at 14:08:31.809 UTC. Orb 955 was successfully collected at 14:08:34.914, after which the review began retracing 99 recorded pickup samples toward the original portal approach.

The failure occurred after collection, during that return. At 14:09:07.352, L12 action 103 timed out near (-3463.675, 3612.375, -570.850). The actual stalled return target and obstruction component were not logged. The generic error's V(0) is the Defeat action's placeholder target, so this evidence does not assign a wall, guardian, door, steering or pickup failure as the cause. A normal failure checkpoint was saved and the process exited normally.

Events.txt preserves the successful milestones, actual summons, Exiguus defeat, Orb collection and terminal timeout. Verification.json summarizes the typed return rows and records hashes of the original invocation, process, preparation and campaign-state files, which remain unchanged. The schema3 state is passed=false and complete=false with an empty error field; the terminal error is therefore documented separately from the log rather than inserted into that original state.

No fresh full-campaign success or independent final-save reload is claimed. The staged earned successes remain separate, and the upcoming diagnostic replay is not represented as already passing.
