# Earned source-lighting preview acceptance

Read-only review of existing Editor 13 evidence: all four cases below completed with native finish markers, native exit status 0, and recorded process exit 0. Their invocation records use the same module SHA256, `C4EF0367290329615AAC007356D0BE5539845ABFFCCF5A078A7E680CA457ED1F`. Each is an isolated continuation of an earned save, rendered offscreen at normal time; none establishes a new empty-profile campaign or a packaged result.

| Case | Native outcome | Save/travel evidence |
| --- | --- | --- |
| [Priest L12 SourcePreview02](Priest-L12-SourcePreview02/Invocation.json) | Quest 3 returned at 12:06:48.579 UTC: exactly **50 gold, 0 XP** | Restored L12; defeated Exiguus and collected Orb; boss chamber plate opened Town exit; saved in `/Game/Maps/WadTown`. [Combat focus report](Priest-L12-SourcePreview02/L12-focus.json) independently records route success. |
| [Priest L12 SourceReturnReload01](Priest-L12-SourceReturnReload01/Review.json) | Independent completed-return reload passed | **18 visited worlds**, **4 completed levels**, stable player options and journal/knowledge/ownership deep-equal. Wallet **6,805 copper**, bank **0**, XP **281,308**, level **5**. Four normal result clicks dismissed the UI without another reward. Baseline bytes remained unchanged; a new verification alias was saved. |
| [Paladin L44 SourcePreview01](Paladin-L44-SourcePreview01/Invocation.json) | Quest 4 returned at 12:07:11.902 UTC: exactly **35 gold, 200,000 XP** | Restored L44, completed encounter/plates/key/gate route, and saved in `/Game/Maps/WadTown`. No independent L44 returned-save reload is established by this case. |
| [Priest L34 SourcePreview01](Priest-L34-SourcePreview01/Invocation.json) | Map-only route completed at 12:07:40.760 UTC | Actual L34 hidden switch, return teleporter, and gate guards verified; traveled to and saved in `/Game/Maps/L151`. **No quest return or reward claimed.** This mode emits no review PNG. |

The native logs are `Saved/Logs/ParityNext-<case>.log`; each case directory contains `Invocation.json` and `ProcessExit.json`. The L12 and L44 source-lighting activation messages identify the original MAP SHA1; L34 also records source-lighting activation after travel into L151.

## Seed and attempt integrity

Rehashing each cloned input slot matched its invocation SHA256:

| Case | Input-slot SHA256 |
| --- | --- |
| Priest L12 SourcePreview02 | `DD7AEB37766FD3D4CCF9391DFCE148B4205BDB0C9EE18D43C85493CC6F866326` |
| Priest L12 SourceReturnReload01 | `BD1FC4DE898D1CCAF6CE59EA90D911161B3C379741B3BC925AD453C1ACB99FA9` |
| Paladin L44 SourcePreview01 | `87673FC2765C6859B5F11EEA20E2871662B0391E66DABFF7F5A5407CDACB135F` |
| Priest L34 SourcePreview01 | `A78D11269048FA845EE0D7221FE7E6F3227EA85C133D78F9C08E4132A9F44B27` |

This round used five L12 launch attempts: Baseline01, Editor02, Editor03, SourcePreview01, and SourcePreview02. Baseline01 failed; Editor02 was deliberately interrupted; Editor03 passed. SourcePreview01 crashed during `BeginPlay` with status 3 and remains a failed launch, although it did not reach the route. SourcePreview02 passed. Counting that startup crash conservatively as an attempt, the five-attempt bound is reached. **Do not launch a sixth full L12 start under the current bound.** The independent completed-return reload is not another full route start. Preparing this summary launched nothing.

## Step 267 assessment

The latest [per-view sprite acceptance](PerViewSpriteAcceptance.json) supplies actual final-color GPU proof on L30, L64, and L151: independent NightVision views, dark/full/NO_SHADING, mid-shade scaling, foreground depth rejection, and restored shared state. [RenderAcceptance.md](RenderAcceptance.md) records its scope and rendering limits. These earned previews add representative movement/combat, L12 full return and independent reload, L44 full return, and L34 travel.

This is **not sufficient to close step 267**. Existing source-feedback timing samples measure the feedback update on controlled candidate/restart cases, not complete frame/GPU cost or packaged resource release:

| Earlier candidate pair | Candidate samples / mean / p95 ms | Restart samples / mean / p95 ms |
| --- | --- | --- |
| L30 | 10 / 0.3513 / 0.6220 | 112 / 0.1092 / 0.1802 |
| L64 | 66 / 0.9916 / 2.3081 | 104 / 0.3446 / 0.6672 |
| L151 | 101 / 0.0132 / 0.0173 | 119 / 0.0102 / 0.0134 |

Those six `SourceFeedback-*/Review-metrics.json` reports record zero cooked lookup resolutions and predate the latest view composition. They cannot prove lookup-payload use or current end-to-end performance. The original source `.LIT` candidate/restart comparisons still need current-postprocess verification; native RGB/indexed palette and distance fidelity remain explicitly bounded. Performance/resource-release acceptance and final packaging are still outstanding. Canonical source-light default promotion remains a separate decision; these isolated opt-in previews did not change canonical map defaults.
