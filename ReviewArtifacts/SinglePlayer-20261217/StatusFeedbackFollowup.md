# Source damage camera and defeated-view feedback proposal

Prepared while native sources are frozen. Root owns Player camera/HUD integration; this file is not a claim of an implemented or passing renderer change.

## Damage-smack camera offset

Original `STATS.C:1103?1111` runs AFTER `StatsChangePlayerHealth(-amt)` and BEFORE the typed damage color loop. `amt` is the aggregate post-resistance/post-armor health hit, before division by damage-element count. ManaDrain does not zero it. Therefore use `Hit.Health`, then the player's actual POST-hit health (including Death Ward/defeat-time vital rules), never raw incoming damage or the remaining health delta.

Exact predicate:

```
if (amt >= 400) {
    gate = cosmetic_rand_0_to_32767() % 1500;
    if (gate < amt || amt > (post_hit_health >> 2)) {
        signed_angle = (cosmetic_rand_0_to_32767() - cosmetic_rand_0_to_32767()) >> 5;
        queue_view_offset(abs(signed_angle));
    }
}
```

The strict comparisons matter: 399 never qualifies; at 400, a gate 400 fails unless the quarter-health condition succeeds; equality with quarter health is not sufficient. The gate draw occurs first even if the second clause guarantees success. Only a successful predicate consumes the two angle draws. `STATS.C:2925?2948` makes the offset nonnegative, despite subtracting the draws. Arithmetic right shift happens BEFORE absolute value: differences -1 and +1 yield 1 and 0 respectively; extrema are 1024 and 1023 angle units. Convert original angle units to the existing native source-angle convention (`units * 360 / 65536`, up to 5.625 degrees); no pitch, roll, positional shake or changed control/actor yaw is requested.

`VIEW.C:174?177,806?809` applies that offset to the rendered view angle once, then clears it. The last queued successful hit replaces an earlier pending offset; offsets do not accumulate. A queued zero also replaces/clears an earlier nonzero value. A failed gate leaves the pending value untouched. While paused the source does not consume the queued offset. Native implementation should compose a private camera result in CalcCamera after the normal camera/earthquake result. Do not change Controller rotation, authoritative aim, movement direction, collision or the actor shared with other viewers. Treat repeated CalcCamera calls in one rendered engine frame consistently (retain an active-frame offset, clear it on the next frame); a new hit after that frame's camera evaluation can remain pending for the next view. Do not serialize this transient one-view effect or add a timed buff.

Use cosmetic FMath randomness, independent from saved NativeWadGameplayRng domains. Muting audio must neither suppress this camera decision nor change gameplay RNG. Exact original RNG ordering/table is outside the approved boundary.

Recommended focused tests:399/400 threshold; strict quarter-health boundary; gate-before-short-circuit behavior; negative-before-absolute rounding; last-writer replacement including zero; paused retention; one rendered-frame consumption; a private second viewer unchanged; gameplay RNG state unchanged; actual incoming typed damage invokes the hook after health and before color.

## Persistent defeated-view filter

`CLIENT.C:3133?3174` primes no additional stats in ClientDied: STATS has already primed vitals, then ClientDied performs optional configured item drops, closes attempted spell state, marks dead and selects death stance, and finally calls `ColorSetFilt(0,-63,-63)`. This is a persistent palette filter, not a 70 Hz-decaying global flash. `COLOR.C:174?190` stores/clamps it separately. `COLOR.C:276?301` adds global transient RGB and persistent filter RGB to the palette BEFORE the final 0..63 clamp. It affects the completed view including the original HUD/cursor.

`CLIENT.C:3182?3229` attempts teleport, then `ColorResetFilt()` sets all filter components to 0; dead state and stance are then restored. The existing native correction keeps the player defeated when no safe entrance exists. Preserve that correction: retain the death tint until a SUCCESSFUL revival; blocked retry cannot clear it. Native dead-state reload should show the same tint immediately, so derive persistent filter from existing IsDefeated rather than adding a save-schema flag. Alive zero-health Death Ward is not defeated and must not receive the tint.

Bounded native integration: compose a temporary copy of the owning player's existing FWadColorFlash at its final HUD color pass. Add `{0,-63,-63}` to the copy while IsDefeated; draw the composite using the already accepted RGB approximation. Never write the tint into the player's transient ColorFlash (it would decay and pollute future flashes). Compose before the single DrawWadColorFlash call, rather than drawing two separate modulation passes: e.g. a transient +63 green must cancel the persistent -63 green before composition. A healthy/revived player's copy adds zero. Each local HUD computes only its own owner's filter; capture/other viewers must not mutate it.

Recommended tests: actual lethal damage holds tint over elapsed needs/effect ticks; alive-zero ward remains untinted; blocked entrance retry retains tint; successful Space release clears only persistent filter and preserves remaining transient damage colors; native dead-save reload derives tint without schema changes; second local viewer remains unaffected; real-RHI proof covers scene+HUD and cancellation with a known positive transient.

## Poison warning and typed flash follow-up

`Saved/AgentWork/dec17_poison_warning.patch` changes only the 0-to-positive poison warning plus actor tests. The source text is `^034You've been poisoned!!!` (`STATS.C:1439?1445`), emitted before the count changes. Further poison hits and already-poisoned loads remain silent while accumulation stays unchanged.

The same patch adds independently specified actual ManaDrain cases: raw 80 causes health 80/mana 80 and magenta 10,-10,10; with native established mana-drain resistance, health 16/mana 20 and magenta 2,-2,2. Original `STATS.C:1031?1101` drains mana first but retains amt through health resolution; the flash then uses final health amt, not raw incoming damage, drained mana or clipped health delta. No gameplay formula was changed.
