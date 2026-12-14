# Paladin earned Undead continuation: objective passed, combat verification blocked

Undead62 returned the original Orb (955) from L12 to Town Hall after L231, L75, L10 and L12. This was an earned continuation of Elmore60's Town 2 Paladin, not a fresh-profile campaign run. One bounded Andrew replay earned the preparation shortfall; three Greater Healing potions (801) were purchased at the original 300 copper each, with no bank adjustment.

**Blocking caveat:** During the Exiguus fight, L12 generator 1000 reported missing pooled creatures 0 through 6. No valid summoned skeletons were observed. Therefore this run verifies the objective and return route only; it does **not** verify source-correct Exiguus combat difficulty. L60 generator 3 also reported missing creatures 0 through 2 during the funding replay. The generator lifecycle defect must be fixed and the affected combat rerun before accepting campaign combat completion.

The copied `UndeadPreparation-journey.json` retains its original `passed: true` and `complete: true` values verbatim. Those automation fields do not override the blocking combat caveat above. `Verification.json` explicitly records `complete_combat_verification: false`.

`Invocation.json` is preserved verbatim: its source field identifies HEAD 3c25b194 at launch. The built working tree already contained the nutrition fix later committed as 13cccbf5; this distinction is preserved rather than rewriting launch provenance. All runs used NullRHI and provide no rendered visual-review claim.

`Events.txt` contains selected objective, travel, generator-warning and normal-exit log events. Save hashes in `Verification.json` identify the original earned seed, copied seed and final Town 3 save. Full logs and saves remain in the named Saved profile.
