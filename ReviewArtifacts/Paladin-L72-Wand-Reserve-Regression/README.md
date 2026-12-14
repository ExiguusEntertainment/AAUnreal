# L72 Wand mana reserve: earned replay passed

Remainder 104's actual failure remains documented in ../Paladin-Current-Remainder104-Verification: the Wand was collected, but Thing 29's missile killed the player before the Town return. Probe 105 restored that run's original L72 arrival checkpoint unchanged; matching original/copy hashes are recorded.

The review candidate preserves the Wand's actual 1500-mana requirement from optional Frost, Confuse and fallback Rejuvenate spending until the Wand test is verified. It also uses already-owned healing when HP falls below 75 percent during L72, including the Wand action. This changes automated tactics, not native spell costs, item effects or enemy rules.

Probe 105 picked up the original Wand, fired with MP 2120 falling to 620, and verified 1000 damage against fire-resistant Apollo at 17:05:31.925 UTC. It completed L72 and returned the objective to Town Hall for 75 gold and zero XP at 17:05:32.758. The final Town 5 save hash, separate invocation/module provenance and selected events are preserved. No identical seven-fizzle history is claimed from this replay.

This is a successful earned-checkpoint regression, not an empty-profile campaign or independent final-save reload proof. Destruction run 106 is separate and has no result claimed here. No source, PLAN or LOG files or processes were changed during evidence collection.

The exact candidate's automation log is incomplete: it records 292 successes and begins SourceMissingPictureFallback without a queue-empty completion line. A shell exit of 0 alone does not establish all 294 tests passed. That claim is withheld. The package build succeeded separately; probe 105's actual gameplay pass remains valid.

A second automation attempt later completed all 294 tests: 293 succeeded and ClassicAudioOptions failed. This is separate from the earlier incomplete 292-success attempt above. No all-294-pass claim is made; the original gameplay result remains a separate observation. The subsequent audio-test correction is not verified by either run.
