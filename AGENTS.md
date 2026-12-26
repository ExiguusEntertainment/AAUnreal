# Project working notes

## Background Unreal testing

- Always pass `-nosplash` to background Unreal Editor, game and commandlet runs, including cooker `AdditionalCookerOptions`. The user wants loading banners hidden for all future automated runs.
- Start background Windows processes with `-WindowStyle Hidden` and keep automated audio muted.
- Use the targeted iteration and milestone workflow in [docs/VerificationWorkflow.md](docs/VerificationWorkflow.md), and follow [docs/VerificationArtifacts.md](docs/VerificationArtifacts.md) when selecting files for Git.
