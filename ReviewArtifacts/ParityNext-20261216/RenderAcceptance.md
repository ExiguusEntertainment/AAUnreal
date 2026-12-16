# Render acceptance — 2026-12-16

The bounded rendering/default-selection acceptance is complete. Canonical source lighting is promoted on all 30 maps and independently reopened with its payload and protected state intact. Full automation 09 passes all 342 tests, and the final Development package passes default-mode GPU, source-feedback/restart and original completed-save compatibility checks. [FinalAcceptance.json](FinalAcceptance.json) binds the actual native reports; this does not establish exact original indexed rendering or a new Shipping release.

| Evidence | Recorded result | What it establishes |
| --- | --- | --- |
| [PerViewSpriteAcceptance.json](PerViewSpriteAcceptance.json) | All three cases passed | Actual migrated sprite materials, final postprocessed color, independent normal/NightVision views, and source SeeDark power. |
| [Automation09 invocation](Automation09-Invocation.json) | 342 successes; queue empty after 342 tests; native exit status 0 | Latest `AAOriginal.WAD` Editor automation passed. Earlier invocations retain their historical counts and source identities. This headless run is separate from GPU evidence. |
| [AllMapStencilPreflight.json](AllMapStencilPreflight.json) | 30 maps; no recorded active custom-depth owners or conflicts | Read-only serialized ownership preflight at the recorded map hashes. It is not runtime coverage of every actor or camera. |
| [ViewShaderRefresh01.json](ViewShaderRefresh01.json) | Passed; refreshed assets and unchanged map hashes recorded | Regenerated view shader exposes `NightVisionPower` and `SourceSpriteMode`. It does not change the default lighting selection. |
| [Packaged L30 per-view capture](PackagedSprite-L30-06/Review.json) | Passed; exact shared-state restoration | Development-package dark/full/NO_SHADING, private NightVision, mid-shade and foreground-depth proof. Earlier failed packaged cases remain failed evidence. |
| [Earned source previews](SourcePreviewAcceptance.md) | Priest L12 and Paladin L44 returns; Priest L34 arrival at L151 | Representative movement/combat and save/travel under source mode. L34 is map-only and claims no Orb quest reward. The earlier acceptance assessment in that document predates the newer pairs and package proof below. |
| [Packaged L12 completed-return reload](Packaged-L12-SourceReload01/Review.json) | Passed; all 18 visited worlds and ownership deep-equal | Independent Development-package return-save compatibility and no repeated result reward; not another complete route start. |
| [Current source-feedback evidence](PromotionPerformance.md) | All three `02` candidate/restart pairs pass | Source/legacy GPU differences, feedback phases/debt and actual saves/restarts with current postprocess composition. Timing is for feedback updates, not whole-frame or allocation/resource-release acceptance. |
| [Canonical lookup preparation](AssetProof/SourceLookupCanonical.summary.json) and [fresh reopening](AssetProof/SourceLookupCanonical-reload.json) | Both passed | Source lookup payloads prepared on all 30 canonical maps and independently reopened; protected actor/art/geometry state retained. Lookup preparation is distinct from changing default mode. |

## Final packaged GPU cases

These successful `02` cases use the current Final2 executable and promoted canonical default source mode. The earlier Editor cases and earlier packaged attempts retain their original results.

| Case | Source type | Geometry pixels | Significant local signal pixels | NightVision versus full-light maximum error | Other normal view change | Mid-shade maximum error | Foreground change |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| [L30](FinalDefaultSprite-L30-02/Review.json) | 4075 | 22,985 | 110 | 0 | 0 | 0.001992 | 0 |
| [L64](FinalDefaultSprite-L64-02/Review.json) | 27 | 13,014 | 10,201 | 0 | 0 | 0.002116 | 0 |
| [L151](FinalDefaultSprite-L151-02/Review.json) | 4072 | 17,899 | 216 | 0 | 0 | 0.002054 | 0 |

Errors use encoded SDR channel values in the range 0–1. Each case passed full-light versus `NO_SHADING`, zero-sector light with maximum NightVision versus normal full light, and sector light 128 (shade 32/63) versus full light. Raw-color-weighted mid-shade mean errors remain below each report's recorded tolerance. NightVision left the independent normal view dark. An opaque swatch 0.1 units in front of the sprite remained unchanged when source sprite processing was toggled.

All three reports record exact restoration of source state, sector override, primitive depth/stencil state, and primitive runtime bytes. Their reports and PNGs remain in the linked case directories.

## Why the earlier proof failed

The earlier failed L30 cases remain failed evidence. Initial capture setup needed consistent final-color exposure and view history. The later lit-color mask also selected one-LSB background dither while excluding dark sprite pixels. Comparing mean signal against maximum pixel noise then rejected a working renderer for a measurement reason.

The accepted cases derive their geometry mask independently from raw SceneColorHDR inverse-opacity alpha below 0.1. They compare final SDR readback on that fixed mask, with repeated full-light controls and matched per-pixel noise. At least 16 geometry pixels must exceed `max(2/255, 3 × local control noise)`; all three cases do. Temporal sequences and grain quantization are controlled and restored. Both private view instances are warmed consistently, and raw/disabled-postprocess diagnostics follow the acceptance captures. This proves a measurable sprite signal without selecting pixels for being bright or substituting a brighter asset.

## Limits and remaining work

Native RGB emission and postprocessing remain an approximation of the original indexed palette, DAC and distance-dependent shading. The three per-view sprite fixtures prove the view-composition behavior; the current source-feedback candidate/restart pairs and separately prepared lookup payload supply their own evidence. Zero lookup-resolution counters in static candidate timing fixtures do not establish exercised moving-owner lookups, and are not relabeled as failures or as proof of lookup use.

All six current `SourceFeedback-*-02` / `Reload02` cases pass their native rendering/state checks. [PromotionPerformance.md](PromotionPerformance.md) records their actual feedback-update costs and limitations. The earlier `01` pairs and earlier failed GPU captures retain their original historical scope.

The native [canonical promotion report](AssetProof/SourceLightingCanonicalPromotion.summary.json) and [fresh saved-map verification](AssetProof/SourceLightingCanonicalPromotion-reload.json) pass for all 30 maps. The protected-state report remains losslessly archived. Final Development cooking/package creation succeeds; Final2 preserves all five content archives from that fresh cook and updates only the narrow verifier executable.

The final package evidence is:

| Case | Actual accepted result |
| --- | --- |
| [Canonical L30 feedback](FinalDefaultFeedback-L30-02/Review-metrics.json) and [independent restart](FinalDefaultFeedback-L30-Reload02/Review-metrics.json) | Default source feedback, GPU comparison, saved phases and restart pass. |
| [Original Priest completed save](Final-Priest-CompatibilityReload03/Review.json) | All 30 worlds and the original final alias deeply match its continuous witness; no duplicate reward. |
| [Original Paladin completed save](Final-Paladin-CompatibilityReload02/Review.json) | All 30 worlds and the original final alias deeply match its continuous witness; no duplicate reward. |
| [Earned L12 source return](Final-L12-SourceReturnReload02/Review.json) | All 18 visited worlds, ownership and advancement match the completed return; ordinary result dismissal grants no second reward. |

Earlier compatibility failures remain failures: the review comparator initially rejected the intended absent-to-1 death-timing provenance marker, and one Priest retry failed during prelaunch copying. The corrected comparator admits that explicit format-only change while retaining health, XP, world, ownership and result-reward comparisons. Only the successful reports and observed process completions are accepted; an exit-status marker alone is insufficient.

PLAN step 267 and the combined active lighting goal are complete at this focused scope. Exact indexed rendering, a new full campaign, Shipping release/installer and broader whole-frame/resource-release work remain separate roadmap items.
