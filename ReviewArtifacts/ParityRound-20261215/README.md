# Integrated source-parity pass

Eleven of the twelve active PLAN checkboxes are complete. The integrated verification item remains open only for a full Priest L12 replay after the reproduced stair correction: its five-attempt bound was reached before the correction. The physical obstruction now passes controlled ordinary and review movement tests at 60 and 120 Hz. No sixth full Priest attempt was launched.

This pass covers the four recommended goals and eight additional bounded PLAN items: boss profile rules; NPC crushing and rising-floor object stacks; L301's dagger generator; authored fire/poison/push hazards; virtual movement ceilings; integrated verification; paid Inn accounting; physical Journal pages; persisted controls and key capture; mouse-hand throws; acid/paralysis rules; and original projectile impacts/audio.

The implementation checkpoint is committed as `42f92b1d`. Its exact source/module identities and all 328 passing native WAD tests are recorded in `SourceInputs.json` and `ImplementationVerification.json`. Eleven saved maps were refreshed and independently reloaded: L12, L34, L301, L30, L75, L10, L52, L41, L44, L70 and L40. The refresh verifies 77 distinct authored hazard placements and preserves unrelated components, references and mesh bytes.

The earned classic UI milestone is committed as `120a517d`; see [UI verification](UI-Verification.md). It restores actual key capture (including the synthetic AnyKey fix), the physical earned page 403 and its accessory data, and normal throwing with an independent airborne checkpoint restart. It keeps the original art and ordinary ownership/equipment controls.

The final Editor 20 suite passes all 331 WAD tests with zero failures, a drained queue and observed process status 0. Game 08 builds and its Development package stages successfully using the eleven refreshed maps from the full cook. The extra corrections include a physically reproduced low-speed stair fix, original ground-creature ledge rejection and escape, a checked L34 corner tangent, and ordinary combat/rejoining before L44's key-door interaction. The final route controls change no enemy statistics, resources, collision or quest rewards.

| Check | Evidence and scope |
| --- | --- |
| Priest Temple, final Editor and normal-time Game 08 | `Priest-L44-Fast04` and `Priest-L44-Rendered03` complete the original 35-gold / 200,000-XP return. The latter verifies saved-map Elymas retreat, the return guard, actual walking rejoin and normal E interaction after flight expires. |
| Paladin Temple, normal-time Game 06 | `Paladin-L44-Rendered01` completes the same exact reward with the restored source creature physics. |
| Priest and Paladin L34, current core and checked corner controls | `Priest-L34-Fast02` and `Paladin-L34-Fast03` reach L151. Earlier `Priest-L34-Rendered01` verifies the crusher route at normal time. These are map exits, not full Orb-quest returns. |
| Paladin L12, current core | `Paladin-L12-Fast05` defeats Exiguus and returns the Orb for 50 gold with actual summons. Earlier `Paladin-L12-Rendered04` completes the normal-time route and emits its native success report/image; its process exit status was not retained, so status 0 is not inferred. |
| Original completed saves, final Editor 20 | Both `*-FinalEditorReload01` cases match all 30 worlds, aliases, ownership and reward handling. |
| Original completed saves, final normal-time Game 08 | Both `*-FinalPackagedReload01` cases pass the same deep checks, with separately observed status 0 and settled Town images. |

These continuations use isolated copies of earned entry saves. Rendered normal-time runs omit benchmark/fixed-step flags and cap rendering at 60 FPS; accelerated checks identify their timing in each Invocation file. Failed attempts remain archived, including the resolved AnyKey capture, worn flight equipment, boss ledge, stair, corner and door-defense cases. A configured TestExit status of 0 never converts a failed native result into a pass.

`CurrentVerification.json` indexes every attempt, including failures and the prevented prelaunch case. `CurrentArchiveFiles.json` records byte-preserving native log and save copies. `FinalSourceInputs.json` and `FinalPackageInputs.json` identify final code and executable/content hashes; Candidate 05/06 manifests preserve earlier identities. Both original campaign executable/content manifests still match, and original profiles remain separate. See `OriginalPackagesUnchanged.json`, the native reports and [remaining verification limits](RemainingIssues.md).

This is not a new empty-profile full campaign or Shipping release. Remaining fidelity work includes complete fixed-point movement/contact/relocation, downward gravity and moving XY supports; broader AI navigation/acceleration/shared RNG; exact indexed shading and cloud translucency; source fragment physics and audio channel scheduling; full modifier-key mappings/options artwork; and exact revival timing. Multiplayer remains planned and must preserve explicit ownership and authoritative effects when introduced.
