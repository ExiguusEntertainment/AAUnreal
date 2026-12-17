# Shipping campaign bridge audit

Read-only audit of `scripts/verify_native_campaign.ps1`, native Shipping bridge, the existing Development observer/driver hookup, campaign observer/reload verifier and staging helper. Native execution remains root-owned. No campaign outcome is claimed here.

## Blocking harness corrections prepared

1. The script built its serialized native argument string before the Shipping filter/append. Shipping therefore retained Development ExecCmds/TestExit and omitted WadShippingRehearsal. The patch serializes after selecting the correct options.
2. The native bridge writes fixed `ShippingRehearsal/Review.json` and `Review.png`; the established outer acceptance expects `Reload.json` and `Reload.png`. The patch maps freshly generated native output to that phase schema.
3. Reload must remove previous native per-process completion JSON and Review JSON/PNG before launch, retaining the continuous observer witness and earned save aliases. Otherwise stale successful native proof can survive a failed launch. Only those three named files are removed; original campaign evidence remains in ReviewArtifacts.

`roadmap_shipping_campaign_harness.patch` also validates native mode/class/boolean fields, verifies both Priest and Paladin observer identity, records actual launch options, disposes the process handle and checks the selected profile matches the original invocation. PowerShell AST parsing passes. The Saved-only argument-construction checker passed all eight phase/configuration/class combinations; it launches no game or other native process.

## Native bridge/source contracts reviewed

- Shipping routes through fixed absolute OpenLevel scenarios, so positional URL advancement is not forwarded. Campaign startup requires an isolated Loop13 ShippingRehearsal profile with no existing saves. The script additionally requires the entire profile path not to exist before the first campaign launch.
- Shipping starts the same independent observer plus `namedcampaignchain` driver used by Development. The FireWand and Paladin flags remain those of the existing passing driver; the bridge adds no resource grant or advancement call.
- Observer success writes its final committed provenance and returns without independently reporting Shipping success. Driver success waits in `PendingCampaignComplete` until that observer file is passed and complete. Either failure exits failed. Thus the successful campaign bridge requires both callbacks, rather than the first successful callback winning.
- The observer enforces fresh level/XP/class identity, source quest runs and map order, reward ledgers, actual objective ownership, bounded retry provenance and all 30 maps. Reload compares the actual final alias and live character to the continuous witness, every archived world's stable fields, transaction/retry records, normal result dismissal and resave. JSON supplies these witnesses when Shipping logs are absent.
- The outer script bounds one fresh campaign process; the existing retry observer permits at most three actual defeated/revived recovery events. Priest/Paladin wall-clock timeouts are finite. Native campaign deadlines are also finite, and the outer process is killed if its shorter selected deadline expires.
- Final reload checks the original native executable SHA-256 and exact archive filename/hash set. The staging helper separately validates actual stable runtime bytes and refuses a concurrently running stable executable. No replacement executable or partial archive set is accepted.

## Optional native evidence hardening

`roadmap_shipping_campaign_native_evidence.patch` explicitly refuses startup ExecCmds and emits distinct `route_driver_completed` and `independent_observer_completed` fields for campaign completion. Existing source gating already enforces the pair; the additional fields make the Shipping JSON independently legible. Apply with `--ignore-space-change` because the existing native file has CRLF line endings. This patch changes proof/guard behavior only, not gameplay.

## Limits

The invocation's sourceCommit currently records working repository HEAD, not independently reconstructed compiler input provenance. Executable/archive hashes prove immutable tested payload identity; source/build-record provenance should continue to use the root-owned package build record. The two prepared patches have not been used in a native Shipping campaign by this lane.
