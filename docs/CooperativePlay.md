# Cooperative play on the Networking branch

## Session rules

One player runs the listen server and plays the leader. Up to three guests join by IPv4 address and optional port (default UDP 7777). Use matching builds on a trusted network. Direct connections provide no account service, encryption, public matchmaking, NAT traversal or host migration. The game never changes firewall rules.

At character selection choose **Host** (Alt+H) or **Join** (Alt+J). Pick a name and class. For Join, use Tab to edit the address and Enter to connect. The host selects and starts the quest in Town. Alt+N in Town opens the leave prompt. COM carries typed messages and the original class sayings. Type `/party` to see who is connected. Outside Town, use Escape and choose **Leave cooperative game**.

### What the host owns

- The server runs gameplay randomness, validates actions, simulates encounters and keeps the shared world. Guests send intentions. Their local inputs, cameras, map display and interface stay local.
- Each player has a separate character, equipment, bag, purse, Bank balance, identification, journal and notes. A new name starts with the selected class kit. No solo character or inventory is imported.
- Ground items belong to the world until the server grants one claim. To transfer an item, drop it for the other player. Anyone in reach can claim a dropped item. There is no protected trade window.
- An active player taking an exit moves the entire party. The party shares its quest, maps, world changes and unlocked shop tier. A connected party member can supply the quest item. Consume it once unless the quest says to keep it. A successful return grants the listed gold and experience once per participating hero. Offline characters do not earn rewards from later outings.

### Saves and reconnects

The leader's name identifies the host's separate `WadCoop_*.sav` campaign. Hosting again with that name resumes it. Use another name to start fresh. F5 on safe ground saves the shared world and characters together. The guest cannot rewind the host or overwrite solo slots.

Guests rejoin by the same name from the same user profile using the same endpoint. Preserve the guest's `Saved/SaveGames/WadPeer_*.id` reconnect file. It is a local bearer key for a trusted network. The server rejects a duplicate active name or a different key for a reserved name. A disconnected character remains in host memory until the next party save. Changes after the last successful save can be lost if the host process stops unexpectedly.

## Acceptance

Track implementation and test results in PLAN.md and LOG.md. These rules describe the target behavior. A successful connection or scripted map tour alone does not establish an earned campaign playthrough. Release acceptance also needs separate computers, real player input, visual and audio review, and installer verification.
