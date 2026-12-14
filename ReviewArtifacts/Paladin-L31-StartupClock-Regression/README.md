# Failed fresh attempt 01: L31 startup-clock observer regression

The packaged empty-profile Paladin campaign did not complete. It traversed L30, L301 and L531, then died from poison 74 at L31's original entrance (148 final damage), dropping thirteen actual inventory objects. Normal grounded recovery retrieved the drops and confirmed all original worn, jewelry, ready and hand ownership without a reload or puzzle reset.

Immediately after successful recovery, the review stopped at L31 action 0 because the startup lift observer first noticed the returned lift well after the strict world-time-nine-second window. Recovery had bypassed this observer. The failure is an observation scheduling regression; these logs do not demonstrate that the native lift itself ran late. The proposed correction keeps the original three/nine-second tolerances and observes before recovery. This artifact makes no claim that the correction has passed.

Invocation, process provenance and typed campaign state are copied verbatim. The typed state retains passed=false, complete=false, four visited maps, one revived defeat and no quest returns. Its error field is empty, so Events.txt separately preserves the actual terminal lift-clock error from the log rather than rewriting the typed state. Verification.json records copy hashes, death, recovery and terminal timing. The original full attempt folder is unchanged.

No fresh campaign completion or final-save reload is claimed. This is compact failed-regression evidence, separate from the staged earned quest successes.
