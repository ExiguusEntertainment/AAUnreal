# Epic Online Services development setup

This is the opt-in Windows development path on the Networking branch. Use the existing **Amulets and Armor** product and two authorized test accounts for the first live check. The ordinary [LAN and solo launchers](CooperativePlay.md) work without a product or an Epic login. Keep the development profile out of installers and source control.

## Use the existing development deployment

1. In the [Epic Developer Portal](https://dev.epicgames.com/portal/) open **Amulets and Armor**. Epic excludes ampersands from product names. Under Product Settings, select the **Live** sandbox and the **AA-Development** deployment on each test machine. Epic enabled only the Live sandbox for this product. **AA-Development** is private and active. The separate public **Live Deployment** is unused by this setup. See [product settings, sandboxes and deployments](https://dev.epicgames.com/docs/dev-portal/product-management).
2. The [client policy](https://dev.epicgames.com/docs/epic-online-services/eos-fundamentals/client-and-client-policy/client-policy-guide) is **AA-P2P-Dev**, Epic's predefined Peer2Peer policy. The untrusted **AA-Win64-Dev** game client requires a signed-in player and supports hosting and searching lobbies. Never put a trusted server, organization or management credential into the client.
3. The draft [Epic Account Services](https://dev.epicgames.com/docs/epic-online-services/accounts-and-social/eos-epic-account-services/getting-started) application uses **Basic Profile** only, with **AA-Win64-Dev** linked. An unreviewed-brand warning is expected in development. Before testing with a second account, check that it has access to both the application and the private deployment. No public brand review, store publication or production rollout was requested.
4. Keep the product ID, sandbox ID, deployment ID, client ID and client secret available locally. Do not paste secrets into chat, logs, screenshots or Git.

## Configure each development PC

Build UnrealAAEditor for Win64 Development with UE 5.6. Run [SetupOnlineCoop.bat](../SetupOnlineCoop.bat) in the project directory. It creates a private copy of the [template](../scripts/templates/AAOnline.ini.example) at `Config/Custom/AAOnline/DefaultEngine.ini` and opens it in Notepad. Running setup again opens the existing file.

For another development PC, use Product Settings > SDK Download & Credentials. Match the existing deployment, client and application. Replace the remaining `YOUR_...` placeholders in the Artifacts entry with the corresponding values. A fresh copy contains five placeholders. Preserve any previously verified product, sandbox and deployment IDs. Retain the quotes. Leave the encryption key field blank. The game keeps its campaign saves on the host's disk. Save the file and close Notepad. The file contains plaintext client settings. Keep the PC and any backups private.

Run `RunOnlineCoop.bat -Check` in a terminal to check local prerequisites without launching Unreal. It verifies the template and required fields. Only a real sign-in can verify permissions. [RunOnlineCoop.bat](../RunOnlineCoop.bat) loads the profile with `-CustomConfig=AAOnline -WadOnline` and starts the game. Unreal's [EOS subsystem](https://dev.epicgames.com/documentation/en-us/unreal-engine/online-subsystem-eos-plugin-in-unreal-engine?application_version=5.6) handles Epic Account Services login, Connect, lobbies and the EOS socket driver.

## Two players on one development PC

[RunOnlineCoopPair.bat](../RunOnlineCoopPair.bat) starts two visible game windows. It reuses an open online host or guest, so running it again only replaces a missing window. `RunOnlineCoopPair.bat -GuestOnly` starts just the guest. Use `-Check` to inspect the launch plan without starting any games.

- **UnrealAA Host** opens on the left with the usual online saves and audio. If your usual game is already hosting, it stays in place. Press Alt+H and enter your existing hero name to resume.
- **UnrealAA Guest** opens on the right, muted, with a separate user directory under `Saved/OnlineCoop/Guest` and a separate EOS cache. Press Alt+J and enter a different hero name. The host still saves the guest character.
- **Use two different Epic accounts.** The sign-in page may recognize the host's browser session. Check the account before approving the guest request. If necessary, use the guest sign-in link in a private browser window with the second account. Keep the link private. If both windows sign in to the same account, the game filters out your own lobby. Refreshing keeps the current account. Close only the guest, run `RunOnlineCoopPair.bat -GuestOnly` and select the other account when signing in again.
- During draft testing Epic requires both accounts to be members of the developer organization with access to this product. A player group alone does not grant sign-in before brand review. See [Epic's access rules](https://dev.epicgames.com/docs/dev-portal/product-management). For a second tester, use a [separate Epic account](https://www.epicgames.com/help/c-ategory_epicaccount/c-epicaccountservices/a22838604) and an [organization invitation](https://dev.epicgames.com/docs/dev-portal/organization-management) limited to the necessary product access.
- Wait until the host reaches Town. In the guest window refresh with F5, select the host's hero, and join. Use `/party` on both sides to verify the roster. A same-PC test cannot confirm cross-router connectivity or relay use.

## Find a game

- **Host** with Alt+H. Enter a hero name, pick a class and choose **Host online**. Complete Epic sign-in in the browser. Hosting advertises your hero name and open slots to other players with development access. Anyone who can see the lobby can request to join. Use a test name.
- **Join** with Alt+J. Enter a different hero name, pick a class and choose **Find games**. Sign in, select the host with the mouse or arrow keys and press Enter or click **Join**. Page Up and Page Down move through results. F5 or R refreshes. Escape cancels the search. No address entry or router changes are required by the launcher.
- The host retains world and character saves. The online slot uses the host's Epic product user ID and hero name, separate from LAN and solo slots. To resume, host on the same PC and deployment with the same Epic account and hero name. A returning guest needs the same Epic account and character name. The host checks the EOS peer against the party membership. No LAN reconnect key is sent for online joins.
- Use Alt+N in Town or **Leave cooperative game** in a dungeon. Ending the host session ends the party. There is no host migration, invitation UI, private password or cloud save sync in this version.

## Live acceptance check

Use matching builds on two PCs with different Epic accounts, preferably behind different routers. Record pass or failure for each step without recording tokens or personal IDs.

1. Cancel Epic sign-in once, then retry. Host and wait for Town. On the guest, refresh and verify the correct name and 1/4 occupancy. Confirm the guest joins without entering an address. Verify both players with `/party`.
2. Enter a dungeon, collect an item, change maps and return. Disconnect the guest and rejoin with the same account and name. Confirm inventory, character and shared quest progress. Try the same name from a different account and expect refusal.
3. Fill all four seats. A full game should disappear on refresh. Leave on the host and confirm the listing disappears. Restart the host, resume the same hero and verify a guest can recover their character. Check the separate LAN save afterward.
4. Confirm the game used EOS sockets. Test a network where the direct path is unavailable and verify a relayed connection with EOS diagnostics before claiming relay coverage. A LAN pass or an ordinary successful join cannot establish that the relay was used.

If the list is empty, check both deployment IDs, account access, build compatibility, host readiness and free slots. If login fails, check the application's linked client and Basic Profile. If lobby creation or search fails, check the client policy. Keep the private profile out of bug reports.

## Local verification on 2026-12-29

UE 5.6 on Win64, Networking candidate Epic03 after `f152335f`. The Editor build snapshot in `Saved/ClassicVerification/Epic03.json` identifies the 471 source inputs and module hashes. The Win64 Shipping target also compiled and linked in 381.22 seconds. No installer was built. Native test reports are under `ReviewArtifacts/NativeIteration/` and separate game logs are under `Saved/NetworkReview/`.

| Check | Result | Elapsed |
| --- | --- | --- |
| Epic02Focus | 6/6 tests passed for route parsing, lobby filters, offline list navigation and direct-IP controls | 179.82 s |
| Epic02Full | 481/481 passed | 191.33 s |
| Epic03Full | 481/481 passed after adjusting the movement test | 156.28 s |
| EpicLAN03 | Two players passed L30, guest Pull, saved door and light state, guest location and a cold restart | about 62 s |
| EpicFour03 | Four players passed duplicate-name refusal, contested pickup, defeat and revival, return to Town, reward and shop checks and a cold restart | about 71 s |

EpicFour02 timed out after the contested pickup. The review now measures displacement from the first movement input after arrival and records the host's observations. EpicFour03 passed with the original server movement and attack checks. The four-player scenario uses a test quest item. Both network checks used separate local processes, 50 ms simulated guest lag and 2% packet loss. They used direct IP with EOS disabled.

Eight isolated synthetic preflight cases passed. They cover a missing profile, placeholders, missing fields, driver changes, valid settings and punctuation restrictions. Epic can issue client secrets containing plus and slash characters. The launcher accepts these in the secret field and rejects them in product IDs. It still rejects embedded artifact delimiters.

## Development service verification on 2026-12-29

Product provisioning and credentials were checked separately from the offline tests. The local profile passed `RunOnlineCoop.bat -Check`. The hidden Win64 Development game launched with the real EOS profile, loaded WadTown, selected EOS as the default online subsystem and received successful platform and product configuration responses. Local evidence is in `Saved/NetworkReview/EpicDev01/Smoke.log`.

A second isolated game reached Epic's browser sign-in flow. The service was still reporting `authorization_pending` when that 89-second test ended. The process exited cleanly without confirming a player login or creating a lobby. Later interactive testing confirmed that sign-in and lobby creation work. Keep the local service logs private.

## Pair launcher verification on 2026-12-29

On the Networking branch after `c57379af`, both interactive UE 5.6 Windows processes reached Town with EOS loaded and received a successful SDK product configuration response. The host log recorded an Epic lobby connection and a ready host. The guest used the separate cache. Rechecking with both open detected both running processes. Local evidence is in `Saved/OnlineCoop/Host/Game.log` and `Saved/OnlineCoop/Guest/Game.log`. These logs can change on subsequent launches.

Eight isolated launcher checks covered host and guest settings, online flags, guest-only mode, adding a guest to an existing host, replacing a closed host, duplicate suppression, an existing offline game and unrelated Editor processes. The guest completed six successful Epic lobby searches while both windows showed the same account identifiers. The browser excludes the local player's own lobby. A second authorized account is still needed to verify discovery, joining and character recovery.
