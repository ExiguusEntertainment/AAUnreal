# Fresh packaged Paladin attempt 02: failed at L31 combat return

This single empty-profile campaign attempt did not complete and did not run final-save reload verification. It used source 446368e1 and the packaged executable/archive hashes recorded in the unchanged Invocation.json. The character visited L30, L301, L531 and L31; no quest turn-in was recorded.

The L31 startup-clock correction was directly exercised: the same entrance defeat dropped thirteen actual inventory objects, while the original lift observer verified top Z188 at three seconds and return Z88 at nine seconds during recovery (log 13:20:27.578 UTC). Normal grounded recovery then retrieved the actual drops and restored original worn, jewelry, ready and hand ownership without reload or puzzle reset at 13:20:44.090. The actual recovery checkpoint was saved immediately afterward. Thus this attempt passed the precise startup-observation regression from attempt 01.

Later, ordinary combat defeated two Druids and the character retraced its recorded corridor from 227 samples to one. At L31 action 27, it stopped near (2919.032, -91.523, 29.150), about 9.48 units from the last recorded target (2926.757, -97.012). The final logged return status had HP1767 and MP2870. At 13:21:25.714 the ten-second no-progress guard rejected the stalled return. A normal failure checkpoint was saved. The logs do not identify the final obstructing component, so they do not establish whether this was a wall, a creature capsule or steering behavior.

Events.txt preserves the successful lift/recovery observations and exact later retrace failure. Verification.json adds a typed summary without modifying original evidence. The original schema3 campaign state remains passed=false and complete=false; its error field is empty, so the terminal error comes from the log and is explicitly recorded separately. Invocation.json, Campaign-process.json and Loop13-campaign-state.json were left unchanged, with their hashes recorded.

This folder makes no fresh campaign completion, full-route success or separate-process reload claim. Staged earned quest evidence remains separate. No post-fix steering result is claimed here.
