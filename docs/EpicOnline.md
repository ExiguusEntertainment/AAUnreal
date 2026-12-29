# Epic Online Services development setup

This is the opt-in Windows development path on the Networking branch. It requires a new Epic product and two authorized test accounts for the first live check. The ordinary [LAN and solo launchers](CooperativePlay.md) work without a product or an Epic login. Keep the development profile out of installers and source control.

## Create the development product

1. In the [Epic Developer Portal](https://dev.epicgames.com/portal/) select the organization that owns Amulets & Armor. Create a product named **Amulets & Armor**. Under Product Settings choose the private development sandbox and its development deployment. Create a development deployment if necessary. Use one deployment for all test machines. See [product settings, sandboxes and deployments](https://dev.epicgames.com/docs/dev-portal/product-management).
2. In Product Settings → Clients, create a policy for a player-hosted game and an **untrusted game client** named `AA-Win64-Dev`. Use Epic's peer-to-peer policy or a least-privilege equivalent that allows authenticated players to create, search, join, update and leave lobbies and use peer-to-peer networking. Never put a trusted server, organization or management credential into the client. See [client policies](https://dev.epicgames.com/docs/epic-online-services/eos-fundamentals/client-and-client-policy/client-policy-guide).
3. In [Epic Account Services](https://dev.epicgames.com/docs/epic-online-services/accounts-and-social/eos-epic-account-services/getting-started), configure the development application, enable Basic Profile and link the game client. Use separate Epic accounts with access to both the application and the private deployment. Check development access restrictions before inviting outside testers. Store publication, public brand approval and production deployment are outside this setup.
4. Keep the product ID, sandbox ID, deployment ID, client ID and client secret available locally. Do not paste secrets into chat, logs, screenshots or Git.

## Configure each development PC

Build UnrealAAEditor for Win64 Development with UE 5.6. Run [SetupOnlineCoop.bat](../SetupOnlineCoop.bat) in the project directory. It creates a private copy of the [template](../scripts/templates/AAOnline.ini.example) at `Config/Custom/AAOnline/DefaultEngine.ini` and opens it in Notepad. Running setup again opens the existing file.

Replace only the five `YOUR_...` placeholders in the Artifacts entry with the matching values. Retain the quotes. Leave the encryption key field blank. The game keeps its campaign saves on the host's disk. Save the file and close Notepad. The file contains plaintext client settings. Keep the PC and any backups private.

Run `RunOnlineCoop.bat -Check` in a terminal to check local prerequisites without launching Unreal. It verifies the template and required fields. Only a real sign-in can verify permissions. [RunOnlineCoop.bat](../RunOnlineCoop.bat) loads the profile with `-CustomConfig=AAOnline -WadOnline` and starts the game. Unreal's [EOS subsystem](https://dev.epicgames.com/documentation/en-us/unreal-engine/online-subsystem-eos-plugin-in-unreal-engine?application_version=5.6) handles Epic Account Services login, Connect, lobbies and the EOS socket driver.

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

The launcher rejected an absent profile, unchanged placeholders, a missing value and an altered driver. A fully populated synthetic profile passed the offline structure check. No real client settings were used. These checks leave live sign-in, discovery, transport, account ownership and relay testing open.
