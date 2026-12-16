# Larger parity pass: December 15–16

Implementation checkpoint: **328 WAD tests pass**, Editor and Development Game builds succeed, and all eleven refreshed maps pass a separate fresh-process reload. Earned routes and rendered UI acceptance are still in progress. This is a Development candidate, not a new Shipping release or complete campaign proof.

The pass restores boss profile rules, NPC crusher injury, recursive rising-floor displacement, authored cloud/push actors, virtual movement ceilings, the L301 dagger generator, paid Inn auditing, physical Journal pages, gameplay controls, throwing, acid corrosion, paralysis and projectile impact feedback. See [SourceAudit.md](SourceAudit.md) for exact scope and limits.

[ImplementationVerification.json](ImplementationVerification.json) indexes the completed checks. [SourceInputs.json](SourceInputs.json) identifies exact compiled source bytes, normalized Git blobs and separate Editor/Game binaries. Native logs, including failed attempts, remain in BuildLogs. Automation 1 had eight failures; Automation 2 had one; Automation 3 passes all 328. Original reports are retained rather than rewritten as passing.

[The refresh report](ParityRound-map-refresh.json) records exact source hazard IDs, new actors, virtual limits, the dagger definition and unchanged prior actor/mesh hashes. [Fresh-process verification](ParityRound-map-fresh-verification.json) confirms those saved results independently. Importer/schema code was unchanged between that check and the final crusher fix; the final fix excludes defeated player viewpoints from source support/crush queries.

The original completed Priest and Paladin campaign packages, profiles and archives remain separate. Focused earned continuations and compatibility reloads will be recorded separately from those older campaigns.
