# Cooperative play on the Networking branch

## Session rules

One player runs the listen server and plays the leader. Up to three guests join by IPv4 address and optional port (default UDP 7777). Use matching builds on a trusted network. Direct connections provide no account service, encryption, public matchmaking, NAT traversal or host migration. The game never changes firewall rules.

At character selection choose **Host** (Alt+H) or **Join** (Alt+J). Pick a name and class. For Join, use Tab to edit the address and Enter to connect. The host selects and starts the quest in Town. Alt+N in Town opens the leave prompt. COM carries typed messages and the original class sayings. Type `/party` to see who is connected. Outside Town, use Escape and choose **Leave cooperative game**.

### What the host owns

- The server runs gameplay randomness, validates actions, simulates encounters and keeps the shared world. Guests send intentions. Their local inputs, cameras, map display and interface stay local.
- Each player has a separate character, equipment, bag, purse, Bank balance, identification, journal and notes. A new name starts with the selected class kit. Global script briefings such as journal page 603 on L32 are shared with each participant. No solo character or inventory is imported.
- Ground items belong to the world until the server grants one claim. To transfer an item, drop it for the other player. Anyone in reach can claim a dropped item. Party members do not block interactions with switches, doors or pickups. Walls and enemies can still block them. There is no protected trade window.
- An active player taking an exit moves the entire party. The party shares its quest, maps, world changes and unlocked shop tier. At a dungeon entrance, the server holds encounters, moving sectors and needs for up to 15 seconds while travelling members reconnect. A connected party member can supply the quest item. Consume it once unless the quest says to keep it. A successful return grants the listed gold and experience once per participating hero. Each returning player can page through and close their own Town Hall result. Offline characters do not earn rewards from later outings.

### Saves and reconnects

The leader's name identifies the host's separate `WadCoop_*.sav` campaign. Hosting again with that name resumes it. Use another name to start fresh. F5 on safe ground saves the shared world and characters together. The guest cannot rewind the host or overwrite solo slots.

Guests rejoin by the same name from the same user profile using the same endpoint. Preserve the guest's `Saved/SaveGames/WadPeer_*.id` reconnect file. It is a local bearer key for a trusted network. The server rejects a duplicate active name or a different key for a reserved name. A disconnected character remains in host memory until the next party save. Changes after the last successful save can be lost if the host process stops unexpectedly.

## Running a local check

Build `UnrealAAEditor Win64 Development` first. From the repository root, run one scenario at a time with a fresh name. The scripts launch hidden, silent Editor game processes bound to loopback, each with an isolated profile under `Saved/NetworkReview`. The networking branch uses the same project and plugin assets for all peers.

```powershell
./scripts/verify_native_coop.ps1 -Name Pair01
./scripts/verify_native_coop.ps1 -Name Dungeon01 -Dungeon
./scripts/verify_native_coop.ps1 -Name Pictures01 -Rendered
./scripts/verify_native_coop.ps1 -Name Latency01 -Three -Impaired
./scripts/verify_native_coop.ps1 -Name Circuit01 -Three -Circuit
./scripts/verify_native_coop.ps1 -Name FullParty01 -Four -Circuit -Impaired
./scripts/verify_native_coop.ps1 -Name Gameplay01 -EarnThrough 1
```

- The pair scenario checks the Bank, reconnect, COM, movement, combat request, shared sector edits, defeat, revival, a guest holding a test quest item, rewards, and restarting the saved campaign.
- `-Dungeon` checks the guest casting Pull with owned runes and saves inside L30 with the guest away from the entrance. It restarts both programs and checks position, the quest, personal records, a partially open door and a changed sector light without reapplying the changes.
- `-Rendered` runs a pair offscreen and saves separate 960 by 600 views of each setup screen, Town Hall and the other hero in L30. The restart runs headlessly.
- `-Three` adds a duplicate login attempt and a new character joining in L30. That player tries to buy the same potion twice before receiving the owner update, then sells it back. With `-Four`, a Knight also joins. The two late arrivals request the same ground item and the host checks for a single grant. `-Impaired` requests 50 ms outbound lag and 2% packet loss on guest drivers.
- `-Circuit` follows the Town catalog through every campaign map. It supplies objectives to exercise ownership and return logic and calls the map transitions directly. It skips the fights and puzzles between exits.
- `-EarnThrough 1` instead uses normal Host gameplay inputs for the first adventure, with a connected guest at each entrance. This is separate from the network circuit. Use `-EarnThrough 7` for all seven quests. The guest stays near the entrance, so this exercises one active route with a connected companion. Input tests do not establish rendered or audio quality.
- A successful hand-in stores a copy of the host save and both character receipts in `Return-0`, `Return-1` and subsequent folders. To resume from a completed quest on the same loopback port, use a new run name with `-RestoreFrom EarlierRun -AfterQuest 1 -EarnThrough 2`. This example replays the second quest from the saved first return. The script verifies both restored receipts before starting. Resumed runs are separate evidence from an uninterrupted fresh start. Keep the local profiles private as they include guest reconnect keys.

## Acceptance

See the [multiplayer verification record](verification/2026-12-28-Networking.md), PLAN.md and LOG.md for tested coverage. These rules describe the target behavior. A successful connection or scripted map tour alone does not establish an earned campaign playthrough. Release acceptance also needs separate computers, real player input, visual and audio review, and installer verification.
