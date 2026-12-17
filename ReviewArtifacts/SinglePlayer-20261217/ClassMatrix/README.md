# Class acceptance matrix: native lifecycle passed

Editor05 FocusedFixtures01 passes this test for all eleven classes; Automation03 independently passes it again. NativeEvidence.json contains the actual per-class lifecycle results. The following describes the source-backed fixture and its limits. `Matrix.json` maps all eleven classes to their source school, starter rune ownership, real starter weapon, controlled refusal probe and existing regression links. `SourceExpected.json` is generated from original STATS/INVENTOR source and binds all referenced source files by SHA1. Reproduce it with `python Saved/AgentWork/prepare_class_matrix_source.py`; it does not read the native class table or saved starter catalog.

## Proposed unique integration test

Apply `Saved/AgentWork/class_lifecycle_matrix.patch` centrally, then run `AAOriginal.WAD.Gameplay.ClassLifecycleMatrix`. This adds one test file only; it changes no production rule or asset. It writes `NativeEvidence.json`, whose expected shape is described by `NativeEvidence.schema.json`.

Each class gets independent `FScopedTestStorage`, an actual Town game mode/player/controller and the same original HUD key handlers as the existing frontend tests. Alt+C, Right, name characters and Enter create the class through the canonical backend. Assertions cover the original base attributes/vitals, fixed starter multiset, five original random foods, water/Identify scroll/common four gold, source ammunition, occupied-slot refusal and refusal to grant a second kit.

The created avatar performs actual retained-hand ready/unready transactions with its owned starter weapon. A declared temporary source-prohibited weapon is added, an actual READY attempt must refuse without displacing ownership, then the probe is removed. The test checks normal keypad rune callbacks against actual source-school owned identities. A temporary fifth-rune exchange distinguishes Arcane/Mage/Cleric mappings, then returns starter quantities. These are controlled fixtures, not earned campaign acquisitions or a claim that Town displays the gameplay rune HUD.

A controlled 2,000-XP grant crosses the original first threshold. The test checks integrated advancement totals, updated maximum vitals and no current-vital refill. It saves the canonical file, destroys the original World AND GameInstance, creates another isolated Town world using only ordinary `WadLoad=<canonical slot>`, and lets the real first player Tick restore it. Class/name, item order, ready/worn ownership, attributes, current/max vitals, XP and purse must match, with no duplicate kit or money. Restore must leave the canonical disk bytes unchanged. The temporary storage namespace is cleaned by the existing scoped backend; original player profiles are never opened.

This is headless native handler/data acceptance. It does not claim rendered Slate/pixel coverage, source-normal-time combat for eleven classes, or eleven complete campaigns. Existing rendered frontend/creation proof and the independent Priest/Paladin campaigns remain separate evidence.

## Existing coverage reused, not reimplemented

- `CharacterSourceGrowth` already checks every original class base and exact weighted growth branch against an independent STATS table. `CharacterSignedExperience` and `CharacterProgressionCapsRestart` cover loss, caps and persistence. The new test adds the missing frontend-to-disk lifecycle, rather than cloning those algorithms.
- `CharacterFrontendEdit/Delete/Legacy`, `CharacterRosterRules`, `CharacterSlotIsolation`, `CharacterLegacyAndDeletion`, `CharacterBeginDestination` and `StarterIdentification` already cover focused editing, password/delete safety, legacy adoption, cross-slot protection, source knowledge and transaction behavior.
- `MovementRuneSpells` compares actual original spell descriptors and uses real rune/cast bindings for Mage, Arcane and Cleric controlled casters. `CreationRuneSpells`, `NightVisionRunes`, `RuneEntryEconomy` and `SpellFeedbackSource` cover related actual effects, costs and school behavior. These are explicit fixtures, not earned spells/campaigns.

The fresh integrated build should run the new lifecycle test plus these existing focused suites. `Matrix.json` remains pending until root records actual native results. Any requested rendered all-class portrait/layout sweep is distinct from these source-rule and disk checks.
