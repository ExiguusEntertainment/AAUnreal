# December 16 ten-goal verification

The active checklist is in `PLAN.md`. This round preserves earlier campaign profiles, packages and source art. It does not publish a new GitHub Release.

## Verified native milestones

- Closed-door movement/opening and independent crusher regressions pass.
- `SliceFixture04` completes all 99 L30 route checkpoints and reaches L301 alive. Its declared Paladin loadout is explicit in `Invocation.json`; normal movement, fights, source opaque-pixel pickup, owned spells and normal regeneration remain active. Actual pretravel character state, ordered inventory, equipment slots, rune ownership, water and poison are compared on arrival. This controlled fixture is separate from an earned campaign. `SliceFixture03` traversed the same route in real time but failed an obsolete one-cast assertion; the benchmark repeat checks actual cast count and retains normal 60 Hz simulation.
- Saved gameplay RNG includes evolving domain/actor streams and versioned migration. `RngResume-Acceptance.json` records independent-process outcome equality despite cosmetic random draws. Limits are documented in `docs/GameplayRngImplementation.md`.
- The source census covers 12,693 CPC sprites and 507 five-mip surface resources. There are 1,294 affected CPC resources and 12 affected surface resources. FIRE/GAS/ELMARK have no reserved pixels.
- `PaletteSprite05` and `PaletteSurface03` pass source-index mask, light exemption, private Night Vision and near-foreground occlusion checks. Surface captures additionally exercise all five authored mips and UV offsets. Spatial postprocess effects are isolated in these cameras; gameplay rendering is unchanged. Native RGB animation is an approximation, with no exact indexed framebuffer requirement.
- Original weapon audio is retained in `ClassicHud`; actual normal-input, cooldown and source-PCM checks pass.
- `WandImpacts01` captures six real collision-created effect families and checks first/next frames, final-frame survival, native expiry and all three fire flames. Native tests also independently cover all 21 projectile mappings, seven saved art families and 14 original impact PCM samples. Exact source shrapnel physics and persisted transient effects are not claimed.
- Initialized NPC/support/displacement/restore tests pass. Flight uses source horizontal acceleration with separately swept, bounded vertical movement. Exact old 45-degree remembered turn timing remains a fidelity limitation.

`Automation05-Results.json` records **385 successful tests, zero failures**, with a real queue-empty witness and log hash. `Editor16-SourceInputs.json` binds the source and module hashes. Native process exit zero alone is never acceptance.

## Asset preservation

`ProtectedContent-FinalAcceptance.json` verifies all 20,486 non-target existing packages are byte-identical, including original textures, meshes and maps. Only the intended 252 existing materials changed; 518 generated assets were added. The bounded repair is idempotent over all 21,256 current packages. Artist/noncanonical overrides remain preserved. Census coverage does not claim every unimported original sprite has a new material binding.

## Shipping boundary

Initial Shipping package/installer construction succeeded. Diagnostic earned Priest and Paladin save reloads, impact captures and source picking pass. `ShippingPaletteSurfacePreflight03` and `ShippingPaletteSpritePreflight02` also pass: 120 surface and 52 sprite reserved texels have zero full/zero-light and private-view error. All five authored surface mips/UV offsets and near-foreground occlusion pass. These explicit probes combine unchanged rehearsal-01 cooked assets with Shipping07 review code; they are not the final coherent installer.

UE 5.6 uses `r.BackbufferQuantizationDitheringOverride`; the former `r.Tonemapper.GrainQuantization` control is absent. Shipping per-view random dither caused the failed earlier comparisons, despite identical paused material GameTime. The capture-only 24-bit noise override, no-AA/no-film-grain controls and spatial isolation retain all original thresholds; renderer CVars are verified restored. No production materials, clock or lighting were changed to obtain these results. `Editor18-SourceInputs.json` binds this fixture-only change; production sources are identical to the 385-test Editor16 inputs.

Final coherent installed-payload verification remains pending. A fresh Shipping character path is distinct from a new full Shipping campaign playthrough.

`Reproduction/README.md` describes the retained local harness snapshots, dependencies, fresh-profile requirements and commands. Failed investigation attempts remain visible in their own immutable directories.
