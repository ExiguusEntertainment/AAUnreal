# Remaining integrated verification issues

Priest L12 did not pass within this round's five-attempt bound. That Game 05 candidate is identified in `Candidate05SourceInputs.json` and `Priest-L12-Rendered05/PackagedLaunch.json`. The last run landed several normal hits on Exiguus, then stopped at Walk 101 while retracing a combat detour. The native result is failure even though Unreal's configured TestExit returns status 0.

At the final obstruction the player was at (-3655.694, 3635.965, -522.850), returning toward the recorded sample (-3665.13, 3636.00, -506.85). The capsule touched `BoxComponent_105`, a thin riser centered at (-3666, 3600, -544), half extent (0.25, 112, 8). Actual movement was grounded, inventory closed and paralysis absent. The source sectors have floors -552 / -536 and ceiling -400, a 16-unit rise with ample source headroom.

The controlled reproduction failed with both ordinary and close-point input at 60 and 120 Hz: the engine rejected the tiny rounded-capsule step and repeatedly cleared velocity. A bounded native-map fallback now validates a real landing, existing 44-unit step limit, original 60-unit headroom and complete collision sweeps, then commits only the requested horizontal movement. Nearby real floor contact supports the flat source footprint after that step. Those four cases and blocked/no-input/clearance/support guards pass within all 331 tests. The complete earned Priest L12 route has not been repeated after this correction because the five-attempt bound is spent. Saving precisely on the transient partial-footprint edge also lacks a dedicated process-reload proof.

The normal-time Priest Temple run also exposed unrestricted ground-creature retreat over a fresh ledge. Its failure is retained as `Priest-L44-Rendered01`. The source ledge rule and escape exception now have a passing native movement test; see `SourceCreatureLedgeAudit.md`. The final-package Temple replay is recorded independently rather than converting the old failure into a pass.

Earlier failures exposed actual controller problems around the newly restored boss retreat: tiny waypoint overshoot, rejecting a capsule straddling a stair, and discarding a valid detour at 300 units. Those corrections have a passing controlled staircase test, and Paladin's earned accelerated L12 turn-in passes. This does not turn the failed Priest route into a pass.

A long quiet interval was also observed early in the packaged Paladin rendered run, after graphics PSO messages and before later route progress. The process resumed. The native log alone does not establish a cause or justify a performance claim; cold startup and PSO preparation need a separate measured follow-up.

The independent original-rule unit fixtures, UI/restart journeys and older-save compatibility checks have their own results. They do not replace the missing Priest L12 route proof or constitute another complete campaign.
