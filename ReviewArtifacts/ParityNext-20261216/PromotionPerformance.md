# Source-preview performance evidence

The latest six controlled source-feedback reviews passed their native rendering/state checks and recorded the following normal-tick source-feedback game-thread update costs. These are the `02` cases with the current view composition, replacing the earlier timing samples for this acceptance decision.

| Case | Samples | Mean update ms | p95 update ms |
| --- | ---: | ---: | ---: |
| [L30 candidate](SourceFeedback-L30-02/Review-metrics.json) | 90 | 0.503118 | 0.992302 |
| [L30 restart](SourceFeedback-L30-Reload02/Review-metrics.json) | 110 | 0.097184 | 0.185400 |
| [L64 candidate](SourceFeedback-L64-02/Review-metrics.json) | 109 | 0.817111 | 1.805600 |
| [L64 restart](SourceFeedback-L64-Reload02/Review-metrics.json) | 107 | 0.237780 | 0.479400 |
| [L151 candidate](SourceFeedback-L151-02/Review-metrics.json) | 119 | 0.009809 | 0.012498 |
| [L151 restart](SourceFeedback-L151-Reload02/Review-metrics.json) | 119 | 0.009577 | 0.012901 |

The acceptance manifest requires actual timing samples and finite nonnegative recorded costs; it introduces no numerical performance budget. Candidate and restart samples are separate observations, not a controlled performance regression ratio. They measure the feedback update, rather than whole-frame CPU/GPU time, long-session allocation, or resource-release behavior. All six report zero cooked lookup resolutions; that counter does not establish cooked-payload exercise in these candidate fixtures. Separate lookup preparation and fresh-disk verification must establish the canonical payload.

Current per-view final-color GPU comparisons and earned source-preview movement/combat/save/travel evidence are indexed by [PromotionAcceptance.json](PromotionAcceptance.json). Packaging evidence includes the actual completed-return reload and [PackagedSprite-L30-06](PackagedSprite-L30-06/Review.json), which passed final-color per-view checks and exact shared-state restoration, with recorded process exit 0. No final release or installer verification is claimed. Native RGB/indexed palette and distance-shading approximations remain recorded limits, rather than invented performance failures.
