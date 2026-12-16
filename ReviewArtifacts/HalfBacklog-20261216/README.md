# December 16 half-backlog round

The selected work covers armor/treasure, ready-hand and consumable rules,
classic Controls and LOOK interactions, original packed art, clouds/ELMARK,
pixel picking, effect clocks and checkpoint policies. PLAN.md records each
bounded package and the remaining fidelity work.

All **366** WAD regressions pass. The final Development build/cook/package
passes normal-input Controls and packed bag/ready art, original-pixel picking,
GPU half-alpha effects and independent phase restoration, save/refusal and
production reload checks. Completed Priest and Paladin saves retain all 30
archived worlds; the earned L12 quest return also independently reloads.
These are compatibility reloads, not new complete campaigns.

The class-permitted Slice setup is verified through original-pixel pickup,
dagger readiness, healing, Guardian combat and class-based leveling, berry use
and delayed gates. **The full old unattended Slice route has not passed.**
It subsequently dies to ordinary creature Thing 403 at point 81. That route,
the observed closed nice-door boundary contact and ordinary attack audio remain
explicit PLAN follow-ups. Original shared RNG, exact indexed rendering,
broader flight/contact simulation, multiplayer and final Shipping/installer
acceptance retain their separate work.

Evidence:

- [Final acceptance and executable/content hashes](Acceptance.json)
- [Lossless asset reports and earlier failures](AssetProof/Verification.json)
- [Armor and treasure](GearTreasure/Verification.json)
- [Stored source scripts](StoredScripts/Verification.json)
- [Packed creature census](PackedCreatures/Verification.json)
- [Bounded class fixture acceptance](SliceFixture04/BoundedClassAcceptance.json)
- [Cooked classic bag and ready art](FinalControls01/Controls-bag-before.png)
- [Cooked opaque-pixel picking](FinalPicking01/Review.json)

Native logs and original report bytes are retained as deterministic gzip
archives; the manifests identify original and compressed SHA-256 values.
Editor source snapshots bind each native module to the exact working C++
inputs. Invocation/exit records identify actual processes and isolated profiles.
An exit code of zero alone is not considered a successful review: the first
L12 clone used a profile name outside that review's isolation family and wrote
no report, so it remains incomplete. The separately cloned, correctly isolated
second attempt passed without another L12 fight.

The local final archive is `Saved/Builds/HalfBacklog-Final-20261216-Win64`
(a junction to the preserved archive on M:). No new GitHub Release or installer
is claimed by this Development verification.
