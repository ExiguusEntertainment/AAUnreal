#!/usr/bin/env python3
"""RC24 exact current source/module full regression and recovery-body preflight gate; optional exclusive ledger. No native launch."""
import argparse, datetime, gzip, hashlib, json, re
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
    p.add_argument('--recovery-body-verification', required=True, type=Path)
    p.add_argument('--output', type=Path)
    p.add_argument('--source-only', action='store_true', help='Post-build source-file check only; does not require unchanged live Editor DLL bytes and cannot write a ledger')
    a = p.parse_args()
    need(re.fullmatch(r'Editor[1-9][0-9]*', a.editor_label), 'Invalid final Editor snapshot label')
    need(not(a.source_only and a.output), 'Source-only post-build check cannot write a prebuild ledger')
    need(a.expected_tests >= 444, 'Full regression must include at least all 444 required tests')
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
    recovery_path = a.recovery_body_verification
    recovery = read(recovery_path)
    need(recovery.get('schema') == 1 and recovery.get('passed') is True and recovery.get('complete') is True
         and recovery.get('bodyOnly') is True and recovery.get('coldSerializedState') is True
         and recovery.get('originalRetryMemoryRestored') is False and recovery.get('fullQuestAcceptanceClaimed') is False
         and recovery.get('freshCampaignClaimed') is False and recovery.get('sourceFailedPriest15RemainsFailed') is True
         and recovery.get('originalSavesPreserved') is True and recovery.get('nativeExitCode') == 0,
         'Recovery-body cold serialized scope/native result/preserved originals failed')
    need(recovery.get('sourceAlias') == 'NativeWadCampaignRecoveryReview'
         and recovery.get('sourceAliasSha256') == 'e3bbc05fe934f88fc9fbfaafe424a90f184ce4443203d573a143a3bafa203821',
         'Recovery-body proof does not bind actual failed Priest15 serialized checkpoint')
    need(recovery.get('declaredEditorSnapshotLabel') == a.editor_label
         and recovery.get('sourceSnapshotSha256') == sha(snapshot_path)
         and recovery.get('recordedLoadedModuleSha256') == modules[MODULE], 'Recovery-body proof does not bind exact current prebuild snapshot/module')
    need(recovery.get('fullRegressionTests') == a.expected_tests
         and recovery.get('fullRegressionVerificationSha256') == sha(a.full_regression_verification),
         'Recovery-body proof does not bind exact current full native regression/count')
    need(recovery.get('originalProfilesPreserved') is True and recovery.get('stagedAlias') == 'NativeWadL12RecoveryBodyReview'
         and recovery.get('stagedAliasSha256') == recovery['sourceAliasSha256'] and recovery.get('stagedAliasBytesEqualOriginal') is True,
         'Body probe must use an exact staged clone and preserve the original profile')
    need(recovery.get('scope') == 'BODYONLY cold serialized L12 recovery body/corridor probe; no original retry memory, full quest or fresh campaign acceptance'
         and re.fullmatch(r'EarnedPriestL12Body[A-Za-z0-9]+', recovery.get('earnedEvidenceName', '')), 'Unexpected recovery-body scope/name')
    for flag in ('actualSwept1025BlockerObserved', 'pushCastObserved', 'pushManaSpendObserved', 'blockerDisplacementObserved',
                 'firstLocalCorridorCleared', 'normalMovementObserved', 'dropsOwnershipPreserved', 'noSourceGrantsObserved',
                 'noActorTeleportsObserved', 'noRegenCheatsObserved'):
        need(recovery.get(flag) is True, 'Missing verified actual recovery-body witness: ' + flag)
    for key in ('initial', 'final'):
        owner = recovery.get(key, {})
        need(owner.get('map') == '/Game/Maps/L12' and owner.get('class') == 4 and owner.get('slot') == 0
             and owner.get('name') == 'Loop9 Priest?' and owner.get('health', 0) > 0 and owner.get('active_quest') == 3
             and owner.get('result_quest') == 2 and owner.get('xp') == 319246 and owner.get('wallet') == 0 and owner.get('bank') == 0,
             'Recovery-body owner/quest/resources differ from actual serialized state: ' + key)
    files = {row['archive']: row for row in recovery['files']}
    need(len(files) == len(recovery['files']), 'Duplicate recovery archive rows')
    recovery_records = []
    for archive, name in [('VerifyProducer.py.gz', 'RecoveryBody-VerifyProducer.py'), ('AcceptanceSchema.json.gz', 'RecoveryBody-AcceptanceSchema.json'),
                          ('StagingManifest.json.gz', 'RecoveryBody-StagingManifest.json'), ('Evidence-RecoveryBody.json.gz', 'RecoveryBody-NativeReport.json')]:
        need(archive in files, 'Missing recovery-body producer/native archive: ' + archive)
        row = files[archive]; packed = (recovery_path.parent / archive).read_bytes(); raw = gzip.decompress(packed)
        need(hashlib.sha256(packed).hexdigest() == row['archiveSha256'] and hashlib.sha256(raw).hexdigest() == row['sha256']
             and len(raw) == row['bytes'] and Path(row['source']).read_bytes() == raw, 'Recovery-body archive/raw binding changed: ' + archive)
        recovery_records.append((Path(row['source']), name))
    need(files['StagingManifest.json.gz']['sha256'] == recovery.get('stagingManifestSha256')
         and files['Evidence-RecoveryBody.json.gz']['sha256'] == recovery.get('nativeBodyReportSha256'), 'Body staging/native-report hash binding differs')
    native_body = read(Path(files['Evidence-RecoveryBody.json.gz']['source']))
    need(native_body.get('passed') is True and native_body.get('complete') is True and native_body.get('error') == ''
         and native_body.get('source_slot') == recovery['stagedAlias'] and native_body.get('map') == 12
         and native_body.get('character_class') == 4 and native_body.get('character_slot') == 0
         and native_body.get('blocker_source_type') == 1025 and native_body.get('blocker_tag') == 'WAD Creature Thing 499'
         and native_body.get('initial_drops') == native_body.get('final_drops') == 32,
         'Archived actual native recovery-body report source/owner/blocker/drops differs')
    historical_snapshot_path = BASE / 'Editor88-SourceInputs.json'
    historical_snapshot = read(historical_snapshot_path)
    history = []
    records = [(snapshot_path, 'ChosenEditorSnapshot.json'), (a.full_regression_verification, 'RequiredFullRegression-Verification.json'),
               (recovery_path, 'RequiredRecoveryBody-Acceptance.json'), (historical_snapshot_path, 'HistoricalSource88-Snapshot.json')] + recovery_records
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
    source101_path = BASE / 'Editor101-SourceInputs.json'; source101 = read(source101_path)
    history101 = []
    for name, failed_flag in [('EarnedPaladinL73Landing02', 'sourceFailedPaladin13RemainsFailed'), ('EarnedPriestL51Retrace03', 'sourceFailedPriest14RemainsFailed')]:
        path = BASE / name / 'Acceptance.json'; prior = read(path)
        need(prior.get('passed') is True and prior.get('complete') is True and prior.get('freshCampaignClaimed') is False
             and prior.get('originalSavesPreserved') is True and prior.get(failed_flag) is True
             and prior.get('declaredEditorSnapshotLabel') == 'Editor101'
             and prior.get('sourceSnapshotSha256') == sha(source101_path)
             and prior.get('recordedLoadedModuleSha256') == source101['modules'][MODULE].lower(), 'Historical Source101 earned proof binding failed: ' + name)
        archive = 'HistoricalSource101-' + name + '-Acceptance.json'
        records.append((path, archive))
        history101.append({'name': name, 'archive': archive, 'sha256': sha(path), 'editorLabel': 'Editor101', 'currentModuleCoverageClaimed': False,
                           'scope': 'Prior accepted Source101 earned chapter proof only; no current recovery/module/fresh coverage claimed.'})
    records.append((source101_path, 'HistoricalSource101-Snapshot.json'))
    builder = ROOT / 'tools/release/BuildWindowsRelease.ps1'
    text = builder.read_text(encoding='utf-8-sig')
    need("'-UbtArgs=-NoUBA -MaxParallelActions=4'" in text and "'-NoUBA'" in text, 'Release builder reviewed NoUBA/concurrency flags changed')
    result = {'schema': 2, 'candidate': 'RC24', 'passed': True, 'preparedUtc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
              'editorLabel': a.editor_label, 'recoveryBodyVerification': str(recovery_path.resolve()), 'recoveryBodyAcceptanceSha256': sha(recovery_path), 'recoveryBodySchemaImplemented': True, 'recoveryBodyLinkedByExactPreBuildSnapshotAndModule': True, 'fullRegressionVerification': str(a.full_regression_verification.resolve()),
              'fullRegressionTests': a.expected_tests, 'finalFullRegressionRequired': True, 'earlierRegressionWaiverUsed': False,
              'sourceSnapshotSha256': sha(snapshot_path), 'moduleHashes': modules, 'sourceFilesVerified': len(snapshot['files']), 'preBuildEvidenceOnly': True, 'postBuildRelinkSnapshotAndFullRegressionRequired': True, 'sourceOnlyPostBuildCheck': a.source_only,
              'builderSha256': sha(builder), 'NoUBAAndMaxParallelActions4Verified': True, 'historicalSource88Proofs': history, 'historicalSource101Proofs': history101, 'historicalSource101SnapshotSha256': sha(source101_path), 'historicalSource101ProofsClaimCurrentModuleCoverage': False, 'historicalSource93L12': {'name': 'EarnedPaladinL12Pursuit03', 'editorLabel': 'Editor93', 'acceptanceSha256': sha(l12_history_path), 'sourceSnapshotSha256': sha(l12_snapshot_path), 'currentModuleCoverageClaimed': False},
              'historicalSource95L74': {'name': 'EarnedPaladinL74Door01', 'editorLabel': 'Editor95', 'acceptanceSha256': sha(l74_history_path), 'sourceSnapshotSha256': sha(l74_snapshot_path), 'currentModuleCoverageClaimed': False},
              'historicalProofsClaimCurrentModuleCoverage': False, 'repairScope': 'QA MAP12 ordinary Push43 recovery only; current serialized recovery-body/module preflight plus current full native regression; accepted Source101 chapters are historical only', 'historicalL12CurrentModuleCoverageClaimed': False, 'destruction03Scope': 'Prior accepted history only; no current-module or fresh campaign coverage claimed.',
              'inputs': [{'path': str(path.resolve()), 'archive': name, 'sha256': sha(path)} for path, name in records],
              'freshCandidateCampaignsStillRequired': True, 'freshCandidateReloadsStillRequired': True,
              'requiredFinalFreshCampaigns': [{'name': 'Paladin15', 'class': 8, 'all30CurrentSourceMapsRequired': True, 'reloadRequired': True, 'status': 'pending'},
                                              {'name': 'Priest16', 'class': 4, 'all30CurrentSourceMapsRequired': True, 'reloadRequired': True, 'status': 'pending'}],
              'priorFailedFreshCampaignsRemainFailed': True, 'installed': False, 'published': False}
    if a.output:
        need(a.output.parent.is_dir() and not a.output.exists() and all(not (a.output.parent / name).exists() for _, name in records), 'Exclusive RC24 ledger outputs exist or parent missing')
        for path, name in records:
            with (a.output.parent / name).open('xb') as stream:
                stream.write(path.read_bytes())
        with a.output.open('x', encoding='utf-8') as stream:
            json.dump(result, stream, indent=2)
            stream.write('\n')
    print(json.dumps(result))

if __name__ == '__main__':
    main()
