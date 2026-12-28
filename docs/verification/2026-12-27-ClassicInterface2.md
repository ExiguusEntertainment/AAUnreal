# Second classic interface review, December 27, 2026

The [second playtest](../PlayerReview-v0.04.md#second-playtest) covered the development version following the [first interface changes](2026-12-27-ClassicInterface.md). This follow-up uses UE 5.6 Editor source `4a2bbd80`. The tagged v0.04 installer remains unchanged.

## Original behavior and decisions

- The player confirmed the illustrated page that follows the title. `TESTME.C` originally selected `BEGIN2` for the shareware edition. This port displays the supplied Exiguus story card after `BEGIN1` for 350 ticks (five seconds) on normal startup. A skip still leads directly to character selection.
- Adventurer is the fallback name for an adopted legacy character. An empty inventory omits all three item lists. The roster now accepts that case without granting equipment or rewriting the save. Partially missing records are rejected. The preview displays the error for the affected slot.
- `BAN00001.FRM`, `BAN00006.FRM`, `BAN00007.FRM` and `TXTBOX.C` supply the Inventory, Finances and Ammunition field bounds, centering, inset, shadow and border rules. Centering divides the field and text widths separately. `BANNER.C` and `SPELLS.C` identify `KEYBACK` for unavailable rune keys and `SPSTRIP` for the spell display at (176, 181).
- `COLOR.C` animates indices 226 through 254. Imported item masks retain all indices above 224 after each item's color translation. Indices 225 and 255 keep their original fixed colors. Of 187 Store and 21 Bank item types, 12 in each service use reserved colors. The 39 by 15 chain leg pictures fit the inclusive grid when drawn one pixel higher.
- Dragging uses the original track dimensions in 320 by 200 coordinates. Arrows and track clicks remain available. Notes, COM, Controls, Options, Look, Town Hall descriptions, quest dialogue and results share the same thumb logic.
- `HARDFORM.C` saves before leaving Town. The Town Hall X checkpoints the selected named character and opens the roster. Service windows close back to Town. `BANKUI.C` uses a left arrow at x=119 to deposit the entire selected denomination and a right arrow at x=131 to withdraw one coin with change. The port uses a copper total for each balance. Refusals now explain the reason.
- `BAN00005.FRM` and `COMWIN.C` provide the single-player COM panel, four voice sets, class assignments, 40 phrases and the 40-character entry field. Say and Enter play a selected voice when the field is empty. Typed messages stay local. Multiplayer transport remains separate.

## Verification

| Check | Result |
| --- | --- |
| Editor and original content | Development Editor built. The interface importer processed 379 item images, retained 45 reserved-color masks and saved all four title images, five banner images, two cursors, two effects and 40 speech clips with no import errors or warnings. |
| Focused automation | 77 of 77 passed in 35.91 seconds. The empty legacy save test runs adoption, preview and Begin with independent storage. It checks that the saved bytes were unchanged and a truncated equipment list is still rejected. |
| Rendered standalone | Passed with 28 captures at 1280 by 800. Ran the full intro, created a Priest, inspected Store and Bank stock, transferred coins, selected Greetings, submitted local text, dragged Notes and returned to the roster. |
| Full native suite | 472 of 472 passed in 151.10 seconds. No crash or verification errors. |

Bank and Store frame pairs changed 12 and 8 logical pixels in the respective stock grids. The starting ring cells changed by 2, 4, 4 and 2 pixels. The top Finances and Ammunition counts began at y=33 and y=27. The Inventory load and page fields both had black shadow pixels. Both rune backgrounds matched the pixel patterns of the original archive entries. The Notes thumb moved from the first line to line 18 of a 36-line note. The isolated character save on disk after Town Hall exit contained the last line, 390 copper in the Bank and 10 copper in the purse.

The first build flagged a shadowed variable in the scrollbar helper. The incremental build passed after it was renamed. The earlier focused run (ClassicTarget6) passed 77 of 77 in 35.92 seconds, but the initial rendered check stopped on a Notes drag. Each Slate input widget now handles only its own drag, and the final check holds a simulated left button across a redraw, moves beyond the track at scaled coordinates and verifies release through the Notes widget.

Local evidence includes `Saved/ClassicUI-Import6`, `Saved/ClassicUI-Render6`, `Saved/ClassicUI-Render7/Screens`, and `ReviewArtifacts/NativeIteration/ClassicTarget6`, `ClassicTarget7` and `ClassicFull7`. The final tests used the same 458-file source snapshot `Saved/ClassicVerification/Classic7.json` (SHA-256 `02343689d1605936ae7b463234c28bf9f73ca2b1db44e90c4a7043c4c234ee20`). The 851,624-byte `ClassicInterface.uasset` has SHA-256 `f3e6ddd97e7a50fbe09e3c824cc04422ba1c9b93a61af69d68b4cf055679c7e0`.

The visual check creates a new Priest. To inspect animated Store stock, it temporarily previews tier one in the isolated Editor scenario, then restores the starting tier before saving. This is a display test and does not demonstrate earned quest progression.

Audio was muted. Listening, a fresh Shipping build, packaged campaigns, installer verification and hands-on review remain pending.
