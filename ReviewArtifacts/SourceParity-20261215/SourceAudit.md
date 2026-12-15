# Crusher and boss-rule source audit

This pass addresses concrete gaps found while reconciling PLAN. Existing Priest and Paladin campaign archives remain historical results for their recorded builds.

Original `Source/` and `Include/` paths below are relative to `Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor`.

## Moving sectors

- `Source/SCRIPT.C`, `IHandleSlidingFloorNice` and `IHandleSlidingCeilingNice`, pause on a source crush query without applying the new height. Blocked slide time and its completion callback must remain pending.
- `Source/MAP.C`, `MapCheckCrushByFloor`, projects `max(object bottom, proposed floor) + object height` against the lowest ceiling of every occupied sector. Equality blocks a nice movement. The ceiling query also blocks at equality.
- `Include/OBJECT.H`, `ObjectGetZ16`, uses a signed right shift. Predicate inputs floor toward negative infinity, including interpolated native surface heights. Smooth native surface geometry is retained.
- `Source/OBJECT.C`, `ObjectIsBeingCrushed`, instead uses strict head greater than ceiling. `Source/PLAYER.C` applies Normal damage of `delta * 30`, with delta measured in source 70-Hz ticks.
- `Source/DOOR.C` uses the same source ceiling check before reopening an obstructed door. Native physical sweeps remain as an additional check.

The implementation uses source player height 60, original positive creature stance height where available, and native actor footprints including adjoining sectors. It retains the earlier nonwalkable-ceiling/depenetration fix. Cached bounds reject distant objects before detailed checks. Full original NPC crushing/death AI, object-stack displacement, fixed-point movement and non-scenery source object collision remain separate limitations.

Multiplayer consideration: slider state and obstruction checks belong to the shared level; each player owns its fractional crushing clock and receives damage separately. Future networking must run the shared decisions and injury authoritatively rather than applying damage on client proxies. These single-player checks do not establish replication readiness.

## Enemy flags

The original records in `Include/CREDATA.H` specify:

| Creature | Melee | Resistance |
| --- | --- | --- |
| Exiguus 1032 | Normal and Mana Drain | Electricity, Fire, Poison |
| Electric Skeleton 1025 | Normal and Electricity | Poison, Electricity |
| Elymas 50158 | Normal and Piercing | Fire |

Elymas's homing projectile remains Fire. The former PLAN statement that his melee was Fire was incorrect.

Exact legacy boss names with source type zero recover these combat flags only. Saved IDs, tags, treasure identity and unrelated AI remain unchanged; an explicit source ID takes precedence. Ordinary Skeleton Knight 1033 does not receive Electric Skeleton rules.

Additional source differences found during the audit remain outside this repair: Exiguus retreat/speed and Elymas regeneration/creature-target chances. Regression fixtures do not establish complete boss AI parity or a new complete campaign run.

## Verification scope

New controlled tests read the original boss mask expressions, exercise actual actor normalization and damage, and check both classes. Moving-sector tests cover height boundaries, nice floor/ceiling pause and resume, saved pending callbacks, scenery/dormant actors, source damage timing and slab collision recovery. Earned-save routes and independent compatibility reloads use newly isolated profiles; no supplies, positions or rewards are granted to those characters.

Results are recorded separately after each check finishes. Rendered real-time runs omit benchmark/fixed-step flags and cap the frame rate at 60; headless accelerated checks are identified in their invocation files. Older full-save compatibility checks are not fresh campaign or same-build campaign-completion claims.
