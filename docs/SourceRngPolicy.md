# Saved gameplay RNG and server authority

User-confirmed direction (December 16): reproducible save/load is required;
reproducing the original game's random table, cursor sequence or synchronous
network simulation is not. The original networking used shared randomness for
lockstep. This port will use an authoritative client/server architecture with
Host/Join support.

This supersedes the earlier decision to require restoration of the original
4,096-entry table and source consumer interleaving. That source census remains
valid historical evidence, not a mandatory implementation specification. No
runtime RNG or networking implementation is claimed by this policy change.

## Save/load contract

- Give authoritative gameplay randomness an explicit, serializable generator.
  An Unreal seeded stream is acceptable. The original generator is also
  acceptable if useful; exact agreement with its old sequence is not required.
- A checkpoint atomically stores the current generator state with the world
  state. For a seed-based generator this can be its current evolving seed;
  another valid representation is an initial seed plus sequence position.
  Storing only the initial seed would restart, rather than resume, the sequence.
  Include a format/algorithm version and every gameplay stream actually used.
- Reloading the same saved world and applying the same authoritative actions
  and event order must reproduce the same subsequent gameplay random results.
  Test actual damage, loot and AI decisions as well as generator values. This
  is not a promise of identical results after different player actions, nor of
  bit-exact cross-platform physics or rendering.
- Prevent presentation randomness (audio variation, particles, text, camera
  effects) from advancing gameplay streams. Muted tests must retain the same
  gameplay outcomes. Use stable identities and separate streams where needed
  to keep unrelated updates from shifting another object's results.
- Preserve state for persisted map revisits; a genuinely new quest/world
  instance can receive a new seed. A restart must not silently reroll an already
  saved outcome or duplicate rewards.
- Older saves have no recoverable random state. Define a versioned, repeatable
  migration and preserve existing character/world progress; never claim to
  reconstruct the missing old sequence or choose a fresh clock-based seed on
  each reload. Record the migrated state in subsequent saves.

## Multiplayer contract

- The server owns gameplay RNG, AI, damage, loot, shared map changes and
  validated inventory/quest transactions. Clients submit requests; they do not
  independently roll authoritative outcomes.
- Host creates a listen server: one player runs the authority and plays locally;
  other players Join as clients. Keep server logic independent of that local
  player's UI/view so the architecture can also support a dedicated server.
  Dedicated-server deployment is not claimed implemented or required this round.
- Replicate authoritative state, outcomes and relevant events. Client prediction
  and interpolation may improve responsiveness, with server correction. Do not
  require clients to stay in lockstep or consume identical random calls.
- Keep per-player state and private visual effects separate from shared world
  state. Multiplayer save ownership and permissions need explicit verification.

Acceptance requires native generator save/resume and fresh-process gameplay
checks, documented legacy migration, muted/unmuted gameplay equivalence, and
Host/Join authority tests when networking is implemented. Exact original-table
comparison, original call ordering and synchronized client simulation are no
longer acceptance requirements. Existing campaign evidence remains unchanged.
