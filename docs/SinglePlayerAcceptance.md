# Single-player completion boundary

This contract implements roadmap steps 1–12. It preserves the user's original-game rules and accepted native-rendering direction while giving the remaining work a finite release gate. Historical unchecked duplicates do not override the completed December 16 ten-item round.

## Required behavior and accepted approximations

| Area | Release requirement | Deliberate boundary |
| --- | --- | --- |
| Campaign and economy | Seven quests and all 30 maps remain completable with normal acquisitions, purchases and legitimate repeat quests. Preserve per-run rewards, progression, ownership and independent save restoration. | A combat loss is not automatically a defect. No injected campaign resources, moved blockers, removed enemies or widened route tolerances may manufacture acceptance. Controlled fixtures stay explicitly labeled. |
| Items, classes and spells | Preserve source school/class permissions, costs/refusals, damage/resistance, equipment effects, status ownership and original inventory/UI interactions. Cover all eleven classes and three schools with a focused matrix. | Existing full Priest/Paladin campaigns do not prove every class combination; catalog tests are separate from campaign playthroughs. |
| Movement and contact | Normal walking, jumps, flight, doors, moving surfaces, stacks and hazards must respect meaningful source rules without embedding actors, false crushing or blocking a legitimate route. | Unreal continuous swept movement is retained. Bit-identical old fixed-point integration is not a blanket requirement; an observed gameplay difference still requires investigation. Remaining turning/timing differences must be recorded rather than silently called exact parity. |
| Presentation | Keep original source art, palette variants, layouts, offsets, animation, meaningful flashes/status feedback and reserved-color behavior. | Native RGB effects and 50% cloud transparency are accepted. Exact indexed framebuffer, DAC and TRANSLUC emulation are not required. Capture-only isolation controls cannot change production appearance to obtain a pass. |
| Audio | Preserve available original samples, authored cue selection, gameplay-relevant ordering, gains, routing and music assignment/transport. Explicitly enumerate unavailable resources. | Automated work stays muted. Original hardware-dependent instrument timbre and subjective mix need an identified reference and outside listening review; a silent transport test cannot close that review. |
| Saves and randomness | Atomically preserve current gameplay RNG state, owned items/effects, progression and applicable world state. Repeatable legacy migration and independent-process checks remain required. | Old DOS RNG interleaving and cosmetic replay equality are not required. Current settled-save restrictions and intentional Town/effect persistence policies remain documented. |
| Performance | Measure a reproducible issue in an isolated run before changing behavior. Transition memory should settle within an explainable budget. | An isolated GPU warning is not a confirmed leak. Editor startup stalls stay closed unless a reproducible symptom returns. |
| Release | Bind exact committed source, Shipping executable, archives, installer and checksums. Verify fresh campaigns, independent final reloads and installer behavior using isolated profiles. | Existing Development campaigns and older-save Shipping compatibility remain useful evidence but do not become a new fresh Shipping campaign. Human review and unavailable-asset dispositions cannot be self-certified by automation. |

## Remaining work rules

1. Find a concrete source-rule or player-visible difference before expanding a completed subsystem. Use actual actors/inputs and independent source data where feasible.
2. Keep tests proportional: strengthen meaningful lifecycle, contact, ownership and restore checks; do not add implementation-mirroring tests for trivial reversible changes.
3. Preserve original source art and prior packages/profiles. HighRes PBR reinterpretation is a separate optional track, with no generation-credit spending in this pass.
4. Keep authority, shared simulation and per-player presentation separate for future Host/Join networking. Roadmap steps 13–21 are not implemented or certified by this single-player round.
5. Complete and archive the reviewable release candidate before requesting any required outside approval. Pending listening/player review or missing-art disposition remains explicitly pending, even if all automated checks pass.

## Closure evidence

Each roadmap step records source findings, fixes or an evidence-backed already-correct result, applicable native tests, process/build identity and remaining limitations. Full campaigns retain their actual quest/map/economy ledgers and independent final-save verification. The release report distinguishes automated passes, accepted approximations, missing assets and required outside review.
