# Checkpoint save policy

The native port supports resumable checkpoints at a settled, grounded state.
In a dungeon, saving refuses while the player is airborne, while a live
projectile remains, or while an earthquake is active. Invalid carried-object
ownership, invalid bag layout, a defeated player, or an unsupported level
snapshot also refuse the save. A refusal leaves the existing slot unchanged.

A transient palette flash permits saving. It is presentation state and does
not become a promise to reproduce the same screen pixels after loading.
Grounded saving resumes when the unsupported transient state ends. Town uses
its existing character/quest checkpoint path rather than airborne dungeon
physics.

This preserves the current native checkpoint format. It does not add midair,
missile-trajectory, earthquake-camera, or exact indexed-renderer serialization.
Future multiplayer checkpoints must be owned by the simulation authority;
these fixtures establish the current standalone behavior only.

`NativeWadSavePolicyReview.cpp` exercises actual player save calls and compares
the real slot bytes after each refusal. A separate process restores the settled
checkpoint through the production `WadLoad` URL, checks position and unchanged
slot bytes, and performs a positive save into a separate review slot. Review
profiles are isolated; none of these fixtures represent earned campaign progress.
