# Project working notes

## Background Unreal testing

- Always pass `-nosplash` to background Unreal Editor, game and commandlet runs, including cooker `AdditionalCookerOptions`. The user wants loading banners hidden for all future automated runs.
- Start background Windows processes with `-WindowStyle Hidden` and keep automated audio muted.
- Use the targeted iteration and milestone workflow in [docs/VerificationWorkflow.md](docs/VerificationWorkflow.md), and follow [docs/VerificationArtifacts.md](docs/VerificationArtifacts.md) when selecting files for Git.

## Testing priorities

- Give native unit and regression tests, multiplayer synchronization and authority, genuine game defects and human multiplayer playtests first priority. Verify individual campaign segments as needed. Uninterrupted automated campaigns and combat tactics are lower priority.
- If a run stalls because of the automated player's playing ability, spend at most 15 minutes on that problem, including retries. Record the map, symptom, evidence and remaining coverage in LOG.md and move on. Do not restart the clock on the same problem or hold up higher-priority work to wait for a full route.
- Investigate actual gameplay and networking defects fully. Preserve reward, save and ownership checks. A controller failure by itself is not evidence of a game defect.
