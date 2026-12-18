# Remaining ordinary campaign item aim/use sites

Read-only audit against the current GameplayReview.cpp; no native execution. Saved proposal: `dec18_remaining_campaign_pixel_pickups.patch` (one verifier file, eight sites). Line numbers refer to the reviewed source and will shift after integration.

| Line | Path | Item / accounting |
| --- | --- | --- |
| 3237 | TickL22TownRoute | Optional earned Jugurtha electrical mace. Wait for actual visible pixel before incrementing the existing maximum 12 E attempts. Preserve physical approach and ten-second bound. |
| 3294 | TickL22TownRoute | Paladin southern L22 cache supplies 807/800. Preserve initial counts, cache steps and 0.4-second use cadence. |
| 3361 | TickL22TownRoute | Paladin L22 Thing 91 Greater Healing 801. Preserve detour, reserve count and 0.4-second cadence. |
| 3417 | TickL22TownRoute | Paladin pre-Journal cure 807 at (-1604,2064). Preserve emergency healing and detour progress. |
| 11186 | TickCampaign | Paladin L20 original Thing 113 Rune 5 (313), at (240,1328). Preserve HasRune completion, combat interruption and return walk. |
| 14604 | TickRavine | Paladin L31 original supply pickups. Preserve +1 count, source coordinates and 0.4-second cadence. |
| 19394 | TickCampaignRecovery | Actual nearby death drop. Wait for real pixel selection before advancing the per-drop 0.75-second retry time or logging an E request. |
| 19441 | TickCampaignRecovery | Final remaining death-drop collection after walking within 42 units. Preserve drop index, object/accessory ownership accounting and normal E. |

All replacements call the existing `AimReviewAtVisiblePickupPixel` before E; none invoke a direct take or change a source interaction range. Waiting for camera settlement does not consume the explicit mace-attempt budget or nearby-recovery use budget. Ordinary door/switch input remains untouched.

Already correct ordinary routes: general campaign Pickup/JumpPickup/generated-drop paths call the generalized CollectCampaignItem; initial L30 dagger/berry use the source-pixel helper; root's current Journal correction waits on the same helper.

Excluded from this ordinary-campaign patch: TickInventoryReview 4093 and TickItemUseReview 4273 are separate item fixtures; TickL25Key 4793 uses PlaceReviewPlayer and capture states in an independent key-door fixture; TickUndeadBoss 7562 is the independent boss/orb fixture, while the whole named campaign uses its Campaign12 action/drop path. TickL60Relic and older Elmore/Undead coordinate interactions belong to separate legacy review modes. Door/switch coordinates in the named L22 and campaign paths are not sprite item selection and must not be replaced with item picking.

The read-only scan script `audit_campaign_aim_use.py` prints actor/coordinate Aim calls followed by E with their enclosing method, enabling repetition of this audit. It is a lexical census supported by the manual route classification above, not a claim that all camera-selection runtime cases have been exercised.
