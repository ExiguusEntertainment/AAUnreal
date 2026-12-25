#!/usr/bin/env python3
"""RC23 exact current source/module full regression and earned L73 gate; optional exclusive ledger. No native launch."""
import argparse, datetime, hashlib, json, re
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
BASE = ROOT / 'ReviewArtifacts/SinglePlayer-20261217'
MODULE = 'Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll'

def need(ok, msg):
    if not ok:
        raise ValueError(msg)

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def read(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--editor-label', required=True)
    p.add_argument('--full-regression-verification', required=True, type=Path)
    p.add_argument('--expected-tests', required=True, type=int)
    p.add_argument('--earned-l73-verification', required=True, type=Path)
    p.add_argument('--earned-priest-l51-verification', required=True, type=Path)
    p.add_argument('--output', type=Path)
    p.add_argument('--source-only', action='store_true', help='Post-build source-file check only; does not require unchanged live Editor DLL bytes and cannot write a ledger')
    a = p.parse_args()
    need(re.fullmatch(r'Editor[1-9][0-9]*', a.editor_label), 'Invalid final Editor snapshot label')
    need(not(a.source_only and a.output), 'Source-only post-build check cannot write a prebuild ledger')
    need(a.expected_tests >= 442, 'Full regression must include at least all 442 existing tests')
    snapshot_path = BASE / (a.editor_label + '-SourceInputs.json')
    snapshot = read(snapshot_path)
    for group in ('files', 'modules'):
        need(snapshot[group], 'Missing final ' + group)
        for rel, pin in snapshot[group].items():
            path = (ROOT / rel).resolve()
            need(path.is_relative_to(ROOT.resolve()), 'Snapshot path escapes project: ' + rel)
            if group == 'files' or not a.source_only:
                need(sha(path) == pin.lower(), 'Actual prebuild ' + group + ' differs from snapshot: ' + rel)
    source_prefix = 'Plugins/AmuletsAndArmorPort/Source/'
    actual_source_files = {path.relative_to(ROOT).as_posix() for path in (ROOT / source_prefix).rglob('*') if path.is_file()}
    need(actual_source_files == {rel for rel in snapshot['files'] if rel.startswith(source_prefix)}, 'Prebuild snapshot does not enumerate every plugin Source file exactly')
    modules = {k: v.lower() for k, v in snapshot['modules'].items()}
    need(MODULE in modules and any(x.endswith('UnrealEditor-AAOriginalTests.dll') for x in modules), 'Missing final production/tests module binding')
    regression = read(a.full_regression_verification)
    need(regression.get('passed') is True and regression.get('complete') is True
         and regression.get('native_exit_code') == 0 and regression.get('native_crash') is False
         and regression.get('tests_passed') == a.expected_tests, 'Actual final full native regression/count failed')
    need(regression.get('source_snapshot_sha256') == sha(snapshot_path), 'Full regression is not bound to exact final snapshot')
    need({k: v.lower() for k, v in regression['module_hashes'].items()} == modules, 'Full regression final module hashes differ')
    l73_path = a.earned_l73_verification
    l73 = read(l73_path)
    need(l73.get('passed') is True and l73.get('complete') is True and l73.get('freshCampaignClaimed') is False
         and l73.get('sourceFailedPaladin13RemainsFailed') is True and l73.get('originalSavesPreserved') is True
         and l73.get('nativeExitCode') == 0, 'Earned L73 scope/native result/preserved originals failed')
    need(l73.get('sourceAlias') == 'NativeWadCampaignL73Review'
         and l73.get('sourceAliasSha256') == '7c493d11396e53089ce92c45bba4f9bd5f65b8a72fdb842bafd1cc968bce08c6', 'Earned L73 does not bind actual failed Paladin13 arrival')
    need(l73.get('declaredEditorSnapshotLabel') == a.editor_label and l73.get('sourceSnapshotSha256') == sha(snapshot_path)
         and l73.get('recordedLoadedModuleSha256') == modules[MODULE], 'Earned L73 does not bind exact final snapshot/module')
    need(l73.get('objectiveType') == 918 and l73.get('objectiveConsumed') is True and l73.get('rewardCopper') == 7500
         and l73.get('sourceRewardXP') == 0 and l73.get('objectiveUsedNormally') is True
         and isinstance(l73.get('wandDamageObserved'), (int, float)) and not isinstance(l73.get('wandDamageObserved'), bool) and l73.get('wandDamageObserved') > 0, 'Earned L73 normal Q5 objective/reward/wand firing failed')
    final = l73.get('final', {})
    need(final.get('map') == '/Game/Maps/WadTown' and final.get('class') == 8 and final.get('health', 0) > 0
         and final.get('active_quest') == -1 and final.get('result_quest') == 5 and final.get('succeeded') is True,
         'Earned L73 lacks actual successful live class-8 normal Town5 return')
    priest_path = a.earned_priest_l51_verification
    priest = read(priest_path)
    need(priest.get('passed') is True and priest.get('complete') is True and priest.get('freshCampaignClaimed') is False
         and priest.get('sourceFailedPriest14RemainsFailed') is True and priest.get('originalSavesPreserved') is True
         and priest.get('nativeExitCode') == 0, 'Earned Priest L51 scope/native result/preserved originals failed')
    need(priest.get('sourceAlias') == 'NativeWadCampaignL51Review'
         and priest.get('sourceAliasSha256') == 'ba52393efd188706fad6a515fbd00461bb4f8bd8ec99fe979073d3c2e7990011', 'Earned Priest L51 does not bind actual failed Priest14 arrival')
    need(priest.get('declaredEditorSnapshotLabel') == a.editor_label and priest.get('sourceSnapshotSha256') == sha(snapshot_path)
         and priest.get('recordedLoadedModuleSha256') == modules[MODULE], 'Earned Priest L51 does not bind exact prebuild snapshot/module')
    need(priest.get('objectiveType') == 380 and priest.get('objectiveConsumed') is True and priest.get('rewardCopper') == 3500
         and priest.get('sourceRewardXP') == 200000, 'Earned Priest L51 normal Q4 objective/reward failed')
    priest_final = priest.get('final', {})
    need(priest_final.get('map') == '/Game/Maps/WadTown' and priest_final.get('class') == 4 and priest_final.get('health', 0) > 0
         and priest_final.get('active_quest') == -1 and priest_final.get('result_quest') == 4 and priest_final.get('succeeded') is True,
         'Earned Priest L51 lacks actual successful live class-4 normal Town4 return')
    historical_snapshot_path = BASE / 'Editor88-SourceInputs.json'
    historical_snapshot = read(historical_snapshot_path)
    history = []
    records = [(snapshot_path, 'ChosenEditorSnapshot.json'), (a.full_regression_verification, 'RequiredFullRegression-Verification.json'),
               (l73_path, 'RequiredEarnedL73-Acceptance.json'), (priest_path, 'RequiredEarnedPriestL51-Acceptance.json'), (historical_snapshot_path, 'HistoricalSource88-Snapshot.json')]
    for name, alias, pin, failed in [
        ('EarnedPaladinL44Footprint01', 'NativeWadCampaignL44Review', '06713337e99e9cf13bb1a39d1e5157f1cc9526149a45c5c43870e25ac4f89976', 'sourceFailedPaladin10RemainsFailed'),
        ('EarnedPaladinL73Headroom03', 'NativeWadCampaignL73Review', '3871b8bb6a2a23f6695187bac5282b70eb173f77c9630840bc64bdddc732b256', 'sourceFailedPaladin09RemainsFailed')]:
        path = BASE / name / 'Acceptance.json'
        prior = read(path)
        need(prior.get('passed') is True and prior.get('complete') is True and prior.get('freshCampaignClaimed') is False
             and prior.get('originalSavesPreserved') is True and prior.get(failed) is True,
             'Historical Source88 proof is missing or overclaimed: ' + name)
        need(prior.get('declaredEditorSnapshotLabel') == 'Editor88' and prior.get('sourceSnapshotSha256') == sha(historical_snapshot_path)
             and prior.get('recordedLoadedModuleSha256') == historical_snapshot['modules'][MODULE].lower()
             and prior.get('sourceAlias') == alias and prior.get('sourceAliasSha256') == pin, 'Historical Source88 binding changed: ' + name)
        archive = 'HistoricalSource88-' + name + '-Acceptance.json'
        records.append((path, archive))
        history.append({'name': name, 'archive': archive, 'sha256': sha(path), 'editorLabel': 'Editor88',
                        'sourceSnapshotSha256': sha(historical_snapshot_path), 'currentModuleCoverageClaimed': False,
                        'scope': 'Prior accepted Source88 earned proof only; common pursuit helper changes are not covered by this historical proof. Current all-30 fresh coverage remains required.'})
    destruction_path = BASE / 'EarnedPaladinDestruction03/Acceptance.json'
    destruction = read(destruction_path)
    need(destruction.get('passed') is True and destruction.get('complete') is True and destruction.get('freshCampaignClaimed') is False
         and destruction.get('objectiveType') == 956 and destruction.get('objectiveConsumed') is True
         and destruction.get('rewardGold') == 100 and destruction.get('rewardXP') == 350000
         and destruction.get('actualQuest6Sequence') == [32, 71, 70, 61, 40], 'Prior accepted paid Destruction03 history failed')
    records.append((destruction_path, 'HistoricalDestruction03-Acceptance.json'))
    l12_history_path = BASE / 'EarnedPaladinL12Pursuit03/Acceptance.json'
    l12_snapshot_path = BASE / 'Editor93-SourceInputs.json'
    l12_history = read(l12_history_path); l12_snapshot = read(l12_snapshot_path)
    need(l12_history.get('passed') is True and l12_history.get('complete') is True
         and l12_history.get('freshCampaignClaimed') is False and l12_history.get('originalSavesPreserved') is True
         and l12_history.get('sourceFailedPaladin11RemainsFailed') is True
         and l12_history.get('sourceSnapshotSha256') == sha(l12_snapshot_path)
         and l12_history.get('recordedLoadedModuleSha256') == l12_snapshot['modules'][MODULE].lower(), 'Historical Source93 L12 proof binding failed')
    records += [(l12_history_path, 'HistoricalSource93-L12Pursuit03-Acceptance.json'), (l12_snapshot_path, 'HistoricalSource93-Snapshot.json')]
    l74_history_path = BASE / 'EarnedPaladinL74Door01/Acceptance.json'
    l74_snapshot_path = BASE / 'Editor95-SourceInputs.json'
    l74_history = read(l74_history_path); l74_snapshot = read(l74_snapshot_path)
    need(l74_history.get('passed') is True and l74_history.get('complete') is True
         and l74_history.get('freshCampaignClaimed') is False and l74_history.get('originalSavesPreserved') is True
         and l74_history.get('sourceFailedPaladin12RemainsFailed') is True
         and l74_history.get('sourceSnapshotSha256') == sha(l74_snapshot_path)
         and l74_history.get('recordedLoadedModuleSha256') == l74_snapshot['modules'][MODULE].lower(), 'Historical Source95 L74 proof binding failed')
    records += [(l74_history_path, 'HistoricalSource95-L74Door01-Acceptance.json'), (l74_snapshot_path, 'HistoricalSource95-Snapshot.json')]
    builder = ROOT / 'tools/release/BuildWindowsRelease.ps1'
    text = builder.read_text(encoding='utf-8-sig')
    need("'-UbtArgs=-NoUBA -MaxParallelActions=4'" in text and "'-NoUBA'" in text, 'Release builder reviewed NoUBA/concurrency flags changed')
    result = {'schema': 2, 'candidate': 'RC23', 'passed': True, 'preparedUtc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
              'editorLabel': a.editor_label, 'earnedL73Verification': str(l73_path.resolve()), 'earnedL73AcceptanceSha256': sha(l73_path),
              'earnedL73LinkedByExactFinalSnapshotAndModule': True, 'earnedPriestL51Verification': str(priest_path.resolve()), 'earnedPriestL51AcceptanceSha256': sha(priest_path), 'earnedPriestL51LinkedByExactPreBuildSnapshotAndModule': True, 'bothEarnedProofsShareExactPreBuildSnapshotAndModule': True, 'fullRegressionVerification': str(a.full_regression_verification.resolve()),
              'fullRegressionTests': a.expected_tests, 'finalFullRegressionRequired': True, 'earlierRegressionWaiverUsed': False,
              'sourceSnapshotSha256': sha(snapshot_path), 'moduleHashes': modules, 'sourceFilesVerified': len(snapshot['files']), 'preBuildEvidenceOnly': True, 'postBuildRelinkSnapshotAndFullRegressionRequired': True, 'sourceOnlyPostBuildCheck': a.source_only,
              'builderSha256': sha(builder), 'NoUBAAndMaxParallelActions4Verified': True, 'historicalSource88Proofs': history, 'historicalSource93L12': {'name': 'EarnedPaladinL12Pursuit03', 'editorLabel': 'Editor93', 'acceptanceSha256': sha(l12_history_path), 'sourceSnapshotSha256': sha(l12_snapshot_path), 'currentModuleCoverageClaimed': False},
              'historicalSource95L74': {'name': 'EarnedPaladinL74Door01', 'editorLabel': 'Editor95', 'acceptanceSha256': sha(l74_history_path), 'sourceSnapshotSha256': sha(l74_snapshot_path), 'currentModuleCoverageClaimed': False},
              'historicalProofsClaimCurrentModuleCoverage': False, 'repairScope': 'Generic QA FlightEnded input cleanup; checked ground-path recovery admitted only for the first grounded L73 Walk after labelled FlightEnded before the boulder. Priest L51 retrace repair scope is qualified by its independent earned receipt. Historical proofs claim no current-module coverage', 'historicalL12CurrentModuleCoverageClaimed': False, 'destruction03Scope': 'Prior accepted history only; no current-module or fresh campaign coverage claimed.',
              'inputs': [{'path': str(path.resolve()), 'archive': name, 'sha256': sha(path)} for path, name in records],
              'freshCandidateCampaignsStillRequired': True, 'freshCandidateReloadsStillRequired': True,
              'requiredFinalFreshCampaigns': [{'name': 'Paladin14', 'class': 8, 'all30CurrentSourceMapsRequired': True, 'reloadRequired': True, 'status': 'pending'},
                                              {'name': 'Priest15', 'class': 4, 'all30CurrentSourceMapsRequired': True, 'reloadRequired': True, 'status': 'pending'}],
              'priorFailedFreshCampaignsRemainFailed': True, 'installed': False, 'published': False}
    if a.output:
        need(a.output.parent.is_dir() and not a.output.exists() and all(not (a.output.parent / name).exists() for _, name in records), 'Exclusive RC23 ledger outputs exist or parent missing')
        for path, name in records:
            with (a.output.parent / name).open('xb') as stream:
                stream.write(path.read_bytes())
        with a.output.open('x', encoding='utf-8') as stream:
            json.dump(result, stream, indent=2)
            stream.write('\n')
    print(json.dumps(result))

if __name__ == '__main__':
    main()
