# Roadmap 2–3 bounded source audit (December 17)

This report distinguishes demonstrated rule gaps from accepted native numerical approximations. It does not certify unrun C++ tests. Root owns the central build, assets and campaign launches.

## Reviewable corrections in this batch

1. Ground NPC destination terrain masks were missing. `CRELOGIC.C:70` defines the default as DIRT|ICE|WATER|MUD, excluding both lava and acid. CREDATA adds lava for Eastern Archer/EVILARCH 1014; Hydra 1022/37886 allows WATER|LAVA only. `IStepForward` reapplies the destination mask even after its existing-edge escape. Native code previously returned immediately on the escape condition and otherwise checked only drops. The new helper and ground-step integration preserve the drop exception while always enforcing the destination terrain mask. Source census checks all 45 non-projectile records. Real initialized actor tests exercise lava/acid refusal, water permission, Eastern Archer lava permission, actual boundary movement and forbidden-to-forbidden escape refusal.

2. Native pursuit previously recomputed direct target input every frame, retaining neither original facing delay nor blocked-side memory. `IApproachTargetDirect` quantizes to 45-degree headings and uses the source face-delay counter; `IHandleBlockedMove` remembers one random turn side, turns on its first two blocked updates, and resets after five updates. The new bounded steering uses the actual per-type delay table, the existing evolving AI RNG only at a new blocked cycle, actual collision/source-terrain checks, and normal movement input. It does not teleport, remove obstacles, change step height or alter combat resources. A climbable-riser preflight prevents misclassifying normal stairs as obstacles; the normal movement component still performs the actual climb.

3. Turn counters are explicit transient actor state with an appended versioned checkpoint payload. The full existing encounter Transform already stores/restores actor yaw. The shared checkpoint patch validates before mutation, restores after health/control/RNG phase, and supplies a safe reset for legacy payloads. The regression uses production disk serialization and an independent fixture world to prove heading/counter/next-turn preservation without extra random draws, malformed-payload refusal and generator reset.

Required root integration patches:

- `Saved/AgentWork/roadmap_ground_mask_fixture.patch`: replace the earlier escape assertion whose destination still overlapped forbidden lava with both refusal at the overlap and success once fully escaped onto dry terrain.
- `Saved/AgentWork/roadmap_source_steering_checkpoint.patch`: append/preflight/write/restore versioned steering metadata. Tagged old saves default to version zero; no asset refresh or blanket save-version bump is required. Existing compatibility/deep-world comparison code must normalize the added legacy defaults if it compares new fields to an old witness.
- `Saved/AgentWork/roadmap_source_steering_step_probe.patch`: actual support/body clearance checks distinguish a climbable riser from a blocking wall; adds a real 16-unit stair proof.

## Already supported, not reopened

The accepted December 16 suite covers real nice-door blocked/opening movement, exterior sealed contact versus actual interior crush, independent other-sector squeeze, initialized NPC crush-before-regeneration cadence, exact health owner restoration, mixed solid/passable/NPC stacks, hanging anchors and no duplicate lift. It also covers all six source flyer acceleration/cap profiles, independent horizontal input and swept vertical motion, real slab/floor/ceiling bounds, Slow/Earthbind/reset behavior, and Hydra complete square/unknown-corner/drop/liquid rules. These remain the baseline; no original fixed-point reconstruction was introduced.

Native source-world solid coverage currently includes scenery, characters and available standalone pickups. Dedicated cloud/ELMARK effects and bolt sprites are not newly treated as solid support. A source-backed additional solid category must be demonstrated before broadening the stack census to arbitrary Unreal actors.

## Follow-up adapters and source census

The shared cooked object descriptor table now supplies the original radius, object/movement attributes and exact INF header hash for all 542 headers. NPCs use their existing movement owner for authored currents and passive residual friction, with actual liquid-height gating, DOES_NOT_FLOW and original movement flags. Voluntary AI movement and externally owned drift remain distinct, and no second actor-level movement integrator was added. Root reports the focused actual current/ownership fixture passed Editor05. The source-fired projectile identity fallback now derives missing identities from CREDATA without overwriting custom nonzero identities or changing damage; its actual AI launch/collision fixture also passed Editor05. Earlier steering tests passed after correcting fixture startup overlap by ordinary physical settling, retaining the pillar and collision assertions.

The independent source-only census is `Roadmap-NPCTerrain-SourceCensus.json` with reproducible reader `audit_roadmap_npc_terrain_source.py`. Across the 30 canonical maps there are 341 authored XY current markers. The supplied global MAP.ANI contains 24 sector states and six side states; every gravity/z-flow field is its unchanged sentinel and it has zero wall states. The optional .SEC loader is commented out in the supplied source; the one noncanonical .SEC sample uses default gravity 1024 and zero z-flow. Thus no supplied canonical authored nondefault gravity, vertical flow or damaging wall-animation case was found. This is a supplied-corpus finding, not an assertion about every historical binary/content pack.

## Remaining concrete contact correction prepared

MAP.C MapSetCeilingHeight synchronously relocates ceiling-stuck objects. Native source support queries already see the new height, but the real scenery obstacle previously waited for Scenery.Tick. L65 sector 150 provides a canonical witness: 25 STAL5/type-124 placements in a scripted moving-ceiling sector. `roadmap_ceiling_mount_sync.patch` adds a narrow owner/sector-matched synchronous mount refresh, preserving artist offsets and hidden bodies while leaving animation/RNG/lighting untouched. Its isolated actual-component regression reads the saved canonical definition and checks raising/lowering, hidden/other-sector/floor owners, and the next ordinary tick. This patch is reviewable, not yet certified by a central run in this report.

## Explicit remaining qualifications

- The floor support resolver and native obstacle system retain accepted continuous/capsule approximations. A scenery box corner can overlap a neighboring source sector beyond the current circular sector query; no canonical gameplay failure was demonstrated in this audit. Correcting every static scenery footprint mount without such a witness would also change authored placement/offset ownership, so no broad geometry rewrite is claimed.
- Steering is a bounded common approach/obstacle correction, not a complete reproduction of every original navigation package. Blind last-seen pursuit, indirect flee variation, and original door-opening permissions require an actual source/type/route witness before a further adapter is justified. Existing line-of-sight/concealment/combat checks remain authoritative. No ordinary campaign defeat was relabeled an AI success.
- Flight still estimates previous horizontal travel from velocity times the source interval rather than storing every fixed-point historical position. Native same-XY guidance and arrival clamping deliberately avoid source bobbing. Accepted continuous movement and RNG boundaries remain intact.
- The source inventory header census maps 452 of 474 compiled descriptors through the source object table; all mapped entries are passable. The 22 unmatched item aliases are explicitly not counted as proven descriptor mappings or invented new solid categories.
- Source death-state/extraData lifetime and Magic Map marker adapters are owned by the other active lane. Their checkpoint/death behavior is not certified by these movement fixtures.

## Related source finding for the root Magic Map lane

`OBJECT.H:493` defines ObjectIsCreature as extraData != NULL. Zero HP marks a creature for destruction, but CRELOGIC retains extraData during the death routine. It clears it in `CreatureDetachFromObject` only after that routine completes. Therefore an instantaneous settled native corpse must not remain a creature forever, while a blanket immediate HP-zero rule also omits the original death transition. This report does not modify Magic Map markers.
