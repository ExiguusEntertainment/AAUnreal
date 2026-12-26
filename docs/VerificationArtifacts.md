# Verification artifacts and Git

Commit source code, required game Content and original assets, reusable verification tools, tests, documentation, and compact milestone results under `docs/verification/`.

Do not add entire generated review directories. New `ReviewArtifacts/` runs are ignored by default, along with existing ignored `Saved/`, build products, and caches. Existing tracked evidence remains historical; this policy does not remove files or rewrite history.

Keep full logs, native profiles, source/module snapshots, packaged executables, screenshots, and detailed failure captures in the local verification archive or an external artifact store. Preserve failed attempts and the exact inputs needed to diagnose them, but avoid collecting disposable Unreal `Intermediate`, pip caches, and regenerated asset-registry caches as proof of gameplay behavior. Save gameplay checkpoints and configuration when relevant.

Use the shared content-addressed evidence store for new verification tooling. Identical source/module bytes are stored once; per-run receipts record hashes, provenance, and actual results. Validate referenced objects before relying on them. A hash or cached archive does not replace running the required tests on changed code.

A compact committed result should identify:

- Source commit and candidate identity.
- Tests actually run, completed count, failures, and wall-clock duration.
- Fresh campaign coverage and independent reload outcomes where required.
- Package/installer checksums and install/smoke/uninstall outcomes where required.
- Location and identity of detailed artifacts, plus pending human reviews and known limitations.

Keep release installers in GitHub Releases after approval, rather than adding release binaries to the source tree. Add a screenshot or small diagnostic fixture to Git only when it has a clear lasting purpose; select that individual file explicitly instead of force-adding a whole ignored run.

For historical cleanup, first preserve any necessary external artifacts and agree on scope. Removing generated files from current tracking and rewriting existing Git/LFS history are separate operations; neither is implied by this policy.
