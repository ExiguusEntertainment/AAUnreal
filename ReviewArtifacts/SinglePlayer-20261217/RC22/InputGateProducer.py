#!/usr/bin/env python3
"""RC22 exact current source/module full regression and earned L74 gate; optional exclusive ledger. No native launch."""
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
    p.add_argument('--earned-l74-verification', required=True, type=Path)
    p.add_argument('--output', type=Path)
    p.add_argument('--source-only', action='store_true', help='Post-build source-file check only; does not require unchanged live Editor DLL bytes and cannot write a ledger')
    a = p.parse_args()
    need(re.fullmatch(r'Editor[1-9][0-9]*', a.editor_label), 'Invalid final Editor snapshot label')
    need(not(a.source_only and a.output), 'Source-only post-build check cannot write a prebuild ledger')
    need(a.expected_tests >= 441, 'Full regression must include at least all 441 existing tests')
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
    l74_path = a.earned_l74_verification
    l74 = read(l74_path)
    need(l74.get('passed') is True and l74.get('complete') is True and l74.get('freshCampaignClaimed') is False
         and l74.get('sourceFailedPaladin12RemainsFailed') is True and l74.get('originalSavesPreserved') is True
         and l74.get('nativeExitCode') == 0, 'Earned L74 scope/native result/preserved originals failed')
    need(l74.get('sourceAlias') == 'NativeWadCampaignL74Review'
         and l74.get('sourceAliasSha256') == '84b2bbc6e8428ab78293a20537c52f4a34d276e0468ef024f796e155ca926f33', 'Earned L74 does not bind actual failed Paladin12 arrival')
    need(l74.get('declaredEditorSnapshotLabel') == a.editor_label and l74.get('sourceSnapshotSha256') == sha(snapshot_path)
         and l74.get('recordedLoadedModuleSha256') == modules[MODULE], 'Earned L74 does not bind exact final snapshot/module')
    need(l74.get('objectiveType') == 918 and l74.get('objectiveConsumed') is True and l74.get('rewardCopper') == 7500
         and l74.get('sourceRewardXP') == 0, 'Earned L74 normal Q5 objective/reward failed')
    final = l74.get('final', {})
    need(final.get('map') == '/Game/Maps/WadTown' and final.get('class') == 8 and final.get('health', 0) > 0
         and final.get('active_quest') == -1 and final.get('result_quest') == 5 and final.get('succeeded') is True,
         'Earned L74 lacks actual successful live class-8 normal Town5 return')
    historical_snapshot_path = BASE / 'Editor88-SourceInputs.json'
    historical_snapshot = read(historical_snapshot_path)
    history = []
    records = [(snapshot_path, 'ChosenEditorSnapshot.json'), (a.full_regression_verification, 'RequiredFullRegression-Verification.json'),
               (l74_path, 'RequiredEarnedL74-Acceptance.json'), (historical_snapshot_path, 'HistoricalSource88-Snapshot.json')]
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
    builder = ROOT / 'tools/release/BuildWindowsRelease.ps1'
    text = builder.read_text(encoding='utf-8-sig')
    need("'-UbtArgs=-NoUBA -MaxParallelActions=4'" in text and "'-NoUBA'" in text, 'Release builder reviewed NoUBA/concurrency flags changed')
    result = {'schema': 2, 'candidate': 'RC22', 'passed': True, 'preparedUtc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
              'editorLabel': a.editor_label, 'earnedL74Verification': str(l74_path.resolve()), 'earnedL74AcceptanceSha256': sha(l74_path),
              'earnedL74LinkedByExactFinalSnapshotAndModule': True, 'fullRegressionVerification': str(a.full_regression_verification.resolve()),
              'fullRegressionTests': a.expected_tests, 'finalFullRegressionRequired': True, 'earlierRegressionWaiverUsed': False,
              'sourceSnapshotSha256': sha(snapshot_path), 'moduleHashes': modules, 'sourceFilesVerified': len(snapshot['files']), 'preBuildEvidenceOnly': True, 'postBuildRelinkSnapshotAndFullRegressionRequired': True, 'sourceOnlyPostBuildCheck': a.source_only,
              'builderSha256': sha(builder), 'NoUBAAndMaxParallelActions4Verified': True, 'historicalSource88Proofs': history, 'historicalSource93L12': {'name': 'EarnedPaladinL12Pursuit03', 'editorLabel': 'Editor93', 'acceptanceSha256': sha(l12_history_path), 'sourceSnapshotSha256': sha(l12_snapshot_path), 'currentModuleCoverageClaimed': False},
              'historicalProofsClaimCurrentModuleCoverage': False, 'repairScope': 'L74 QA route reopens ordinary door after combat; prior L12 is historical only', 'historicalL12CurrentModuleCoverageClaimed': False, 'destruction03Scope': 'Prior accepted history only; no current-module or fresh campaign coverage claimed.',
              'inputs': [{'path': str(path.resolve()), 'archive': name, 'sha256': sha(path)} for path, name in records],
              'freshCandidateCampaignsStillRequired': True, 'freshCandidateReloadsStillRequired': True,
              'requiredFinalFreshCampaigns': [{'name': 'Paladin13', 'class': 8, 'all30CurrentSourceMapsRequired': True, 'reloadRequired': True, 'status': 'pending'},
                                              {'name': 'Priest14', 'class': 4, 'all30CurrentSourceMapsRequired': True, 'reloadRequired': True, 'status': 'pending'}],
              'priorFailedFreshCampaignsRemainFailed': True, 'installed': False, 'published': False}
    if a.output:
        need(a.output.parent.is_dir() and not a.output.exists() and all(not (a.output.parent / name).exists() for _, name in records), 'Exclusive RC22 ledger outputs exist or parent missing')
        for path, name in records:
            with (a.output.parent / name).open('xb') as stream:
                stream.write(path.read_bytes())
        with a.output.open('x', encoding='utf-8') as stream:
            json.dump(result, stream, indent=2)
            stream.write('\n')
    print(json.dumps(result))

if __name__ == '__main__':
    main()
