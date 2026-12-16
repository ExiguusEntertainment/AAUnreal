# Source random-state policy

Decision for the remaining deterministic-RNG task: restore the original shared
table and cursor as a **versioned world simulation mode**, after the complete
consumer audit. Do not replace loot RNG independently or switch an existing
world halfway through its simulation. This decision does not claim that the
source sequence is currently implemented.

`RANDOM.C` contains 4,096 uint16 entries. `RandomValue` advances the cursor
before reading and wraps with `size-1`; `RandomReset` sets the cursor to zero.
`CLIENT.C` resets it immediately before the original `MapLoad` call. Creature
wandering, targeting, retreat, treasure and some sound-event choices consume the
shared sequence. Muting automation must not suppress simulation RNG consumption.

The implementation contract is:

- A genuinely new map/quest instance starts at source cursor zero. Its first
  request returns entry 1, rather than entry 0. Ordinary save/load resumes the
  saved cursor; it never reseeds or resets it.
- The simulation authority owns the cursor. Future multiplayer clients submit
  validated actions; they must not independently consume gameplay random values.
  Stable source event ordering, including simultaneous actors, is part of the
  restoration. Merely copying the table does not reproduce the source sequence.
- Each checkpoint atomically records mode/version, table identity and cursor
  with the world state that consumed those values. Reject invalid versions,
  table identities and out-of-range cursors before applying any state.
- Native revisits resume a persisted world's cursor. This is an explicit
  extension of the original map-load reset, consistent with this port's saved
  world revisits. A legitimately restarted quest creates fresh world states.
- Older checkpoints cannot reveal the source cursor. Preserve their declared
  native RNG mode instead of inventing a recovered cursor. A complete future
  migration must define the new-instance boundary and retain old-save support.
- Camera/text effects that already use private visual randomness remain private.
  Audit every original `RandomValue` consumer before deciding that a particular
  sound or visual event is presentation-only.

Acceptance for implementation will require the exact table/first/wrap sequence,
all-consumer source coverage, deterministic actor scheduling, atomic cursor
save/reload, old-mode continuation, muted/unmuted equivalence and multiplayer
authority/replay checks. The current completed campaigns retain their recorded
native RNG behavior and remain evidence for those builds.
