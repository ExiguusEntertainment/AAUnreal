# Legacy boolean missile-lock checkpoints

Decision: preserve the existing conservative meaning of `ScriptLockedDoors`.
A legacy boolean lock stays an absolute lock (65535); do not infer a number of
missile hits or silently turn it into an ordinary strength-10 lock.

The older format did not store the volley count. No deterministic conversion
can distinguish one hit from five, or prove that an unrelated scripted lock was
the old missile bug. Current `DoorLockStrengths` records exact strengths 0..255;
new missile hits use the source plus-ten/saturation rule. A boolean legacy flag
continues to take precedence if both fields are present.

Normal source-supported unlock/pick actions may change that lock through their
existing rules. Merely loading, resaving, supplying a key, or using ordinary
Unlock magic must not reinterpret a legacy absolute flag as an ordinary lock.
The versioned save writer preserves the flag until a real gameplay action
removes it. A normal quest replay can reset that quest's world; no special
resource grant, silent door opening or fabricated hit history is introduced.

Validation remains strict: both containers may reference only actual doors,
numeric strengths must stay in 0..255, and rejection must leave the live world
and previous disk save unchanged. Verification should cover missing numeric
maps, boolean plus numeric precedence, resistance to ordinary lock magic,
legitimate absolute-unlock actions, round trips and invalid-door rejection.

This closes the migration **decision**, not a claim that an unknowable original
numeric strength has been recovered.
