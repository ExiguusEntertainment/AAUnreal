# Moving sectors and enemy source rules: December 15 verification

The source candidate in commit `5c1725b0` passed all 304 WAD automation tests, six earned-save route continuations, three normal-time packaged route checks and four independent older-save compatibility checks. Editor and Development Game builds succeeded. These focused checks do not replace a fresh full campaign or Shipping installer acceptance.

The changes restore nice floor/ceiling obstruction pauses, source player crushing damage and door head clearance, plus the original combat masks for Exiguus, Electric Skeletons and Elymas. Elymas uses Piercing melee and Fire projectiles; the earlier PLAN description of Fire melee was incorrect. See [SourceAudit.md](SourceAudit.md) for source references, multiplayer considerations and remaining physics/AI differences.

| Checks | Result and scope |
| --- | --- |
| Automation | 304 passed, zero failures, queue drained and native exit status 0; seven crusher and three boss test groups added. Controlled fixtures are separate from earned routes. |
| Priest and Paladin L12, accelerated | Both reached the real quest 3 turn-in: 50 gold, 0 experience. |
| Priest and Paladin L44, accelerated | Both reached the real quest 4 turn-in: 35 gold, 200,000 experience. |
| Priest and Paladin L34, accelerated | Both traversed the crusher route and arrived at L151; no complete Orb quest reward claim. |
| Priest L12, packaged normal time | Quest 3 turn-in passed. [Turn-in image](Priest-L12-Rendered01/Review-town-success.png). |
| Paladin L44, packaged normal time | Quest 4 turn-in passed. [Turn-in image](Paladin-L44-Rendered01/Review-town-success.png) caught an active source flash; use the settled reload image below to review the normal palette. |
| Priest L34, packaged normal time | Crusher route and L151 arrival passed. This map-only mode emits no screenshot; its native log records completion. |
| Priest and Paladin final saves, Editor | Both independently reloaded and matched all 30 worlds, final aliases, ownership/advancement and reward handling against their original continuous witnesses. |
| Priest and Paladin final saves, packaged normal time | Both passed the same independent deep reload checks. Settled Town images: [Priest](Priest-PackagedReload01/Review.png), [Paladin](Paladin-PackagedReload01/Review.png). |

Rendered runs use offscreen rendering, variable simulation time and a 60 FPS cap; they omit benchmark/fixed-step flags. Accelerated runs are explicitly identified in their Invocation files. Earned routes copy existing entry saves into isolated profiles without granting supplies, positions or rewards. Compatibility reloads copy the completed original campaigns and immutable witnesses; they establish compatibility rather than a new campaign completion on this candidate.

[Verification.json](Verification.json) is the derived final index. [SourceInputs.json](SourceInputs.json) identifies the exact compiled source bytes, normalized Git blobs, Editor module and packaged executable. [ArchiveFiles.json](ArchiveFiles.json) records byte hashes and original locations for archived native logs and final canonical saves. Native Invocation files, reload reports and copied continuous witnesses remain unmodified. BuildLogs includes the two failed compile attempts as well as the corrected successful Editor build, automation log and successful Game staging log. Their original encodings are preserved.

The original successful Priest and Paladin campaign packages were rehashed: both executables and all five content files still match their original invocation manifests. Their profiles and archives remain separate. No new release or installer was produced.

Remaining work includes NPC crushing/death behavior, object stacks, complete fixed-point movement parity and broader boss movement/regeneration/chance differences. These remain open in PLAN.md. All test and build processes launched for this round have exited.
