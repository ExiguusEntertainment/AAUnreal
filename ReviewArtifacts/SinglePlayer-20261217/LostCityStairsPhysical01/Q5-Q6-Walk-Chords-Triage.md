# Bounded source route audit

Only consecutive authored Walk→Walk transitions were scanned, using original MAP files and source object definitions. No Unreal processes, live changes or profile writes. Q5 maps are L74/L73/L72; Q6 maps are L32/L71/L70/L61/L40. L60/L64/L65 belong to earlier quests and were not added to this scope.

The JSON records all source warnings, including stateful false positives. A warning is not a native traversal failure. The second report counts no-coordinate actions too, preserving exact original action indices.

## Highest confidence static geometry contacts

- **L73 (-2617,880)→(-1969,920):** source one-sided wall 94 is the horizontal north boundary from (-2592,928) to (-1984,928). Chord clearance falls to 8.909, below actual player radius 10. Sector 27 has floor 48, ceiling 152, activity 0 and tag 0. This is stronger than arrival-margin-only risk.
- **L73 (-1969,976)→(-2025,1086):** chord intersects source one-sided wall 82, from (-2016,1056) to (-1984,1056), exactly. Sector 25 has floor 80, ceiling 168, activity 0 and tag 0. It needs an approach through the actual stair/corridor rather than crossing its cap.
- **L74 (-889,953)→(-441,1001):** already reproduced. Source arch proof is separately recorded in `L74-North-Stair-Arch02.json`; root/equipment agent are preparing the bounded route correction and actual physical proof.

## Real solid scenery on direct chords, possibly handled by existing detours

- **L73 (-3128,-562)→(-3048,-343):** chair Thing 82 at (-3114,-517), full type 137, source radius 10, attributes 0, health 0, floor 136, CPC height 63. Chord passes 2.29 from its center, so it cannot simply walk over this chair with maximum step 44. Existing generic scenery avoidance may handle it; no native failure is claimed.
- **L61 (440,3156)→(86,2275):** Tree7 Thing 6 at (128,2328), radius 15, attributes 0, floor 0, CPC height 58; center clearance 19.21 is below combined player/obstacle radii 25.
- **L61 (-960,1976)→(-1976,1776):** Tree7 Thing 9 at (-1856,1800), same source rules; center clearance 0.371. These trees are ordinary solid objects and stay intact. Existing scenery detours may handle them.

## Warnings that are not established defects

- Hanging brafir objects have 29-unit frames and ObjMoveAttr 512. For example L73 Thing 46 hangs from ceiling 264, bottom 235, above the floor 136 + source player height 60 = 196. Its 2D chord proximity does not block ordinary walking there.
- L40 timed lifts and gate41 are explicitly changed before the flagged walks: `TouchSector`18/19 and `Floor`51/10, followed by the two switches and `Ceiling`41. Original initial floor/ceiling values therefore cannot establish a route defect.
- Falls exceeding44 are not upward steps; JSON reports absolute changes to avoid hiding them but does not label them automatically illegal.
- L71/L70/L61 initial large upward changes require their actual existing earned state and earlier source activities checked. No runtime fix is proposed from initial geometry alone.
- Many 10–22 wall clearances exceed actual radius10 but leave less than full arrival12 margin. They are navigation robustness warnings, not guaranteed collisions.

Source CPP and MAP hashes are embedded in the JSON. Actual actors, native collision thickness and current surface phases remain root-controlled verification work.
