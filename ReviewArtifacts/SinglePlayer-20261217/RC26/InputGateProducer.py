#!/usr/bin/env python3
"""RC26 exact current source/module full regression and recovery-trail preflight gate; optional exclusive ledger. No native launch."""
import argparse, datetime, gzip, hashlib, importlib.util, json, re, sys
sys.dont_write_bytecode=True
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
    p.add_argument('--recovery-trail-verification', required=True, type=Path)
    p.add_argument('--output', type=Path)
    p.add_argument('--source-only', action='store_true', help='Post-build source-file check only; does not require unchanged live Editor DLL bytes and cannot write a ledger')
    a = p.parse_args()
    need(re.fullmatch(r'Editor[1-9][0-9]*', a.editor_label), 'Invalid final Editor snapshot label')
    need(not(a.source_only and a.output), 'Source-only post-build check cannot write a prebuild ledger')
    need(a.expected_tests >= 448, 'Full regression must include at least all 448 required tests')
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
    trail_path = a.recovery_trail_verification
    trail = read(trail_path)
    need(trail.get('schema') == 1 and trail.get('passed') is True and trail.get('complete') is True
         and trail.get('chapterOnly') is True and trail.get('coldEarnedArrival') is True
         and trail.get('originalRetryMemoryRestored') is False and trail.get('freshCampaignClaimed') is False
         and trail.get('fullCampaignAcceptanceClaimed') is False and trail.get('sourceFailedPriest16RemainsFailed') is True
         and trail.get('originalSavesPreserved') is True and trail.get('originalProfilesPreserved') is True
         and trail.get('nativeExitCode') == 0, 'Current cold earned Priest16 chapter scope/native/original preservation failed')
    need(trail.get('verifierVersion') == 3 and trail.get('sourceFailedPriest17RemainsFailed') is True
         and trail.get('priest16And17ArrivalBytesEqual') is True and trail.get('equivalentPriest17SourceProfilePreserved') is True
         and trail.get('equivalentPriest17SourceAliasSha256') == 'cf4226258b694b88e241c6f665dc4631c624bd4d994e16f0153e28619d779de6',
         'Actual v03 equivalent Priest17 source/failure/profile preservation binding failed')
    need(trail.get('sourceAlias') == 'NativeWadCampaignL12Review'
         and trail.get('sourceAliasSha256') == 'cf4226258b694b88e241c6f665dc4631c624bd4d994e16f0153e28619d779de6', 'Actual Priest16 L12 arrival binding differs')
    need(trail.get('declaredEditorSnapshotLabel') == a.editor_label and trail.get('sourceSnapshotSha256') == sha(snapshot_path)
         and trail.get('recordedLoadedModuleSha256') == modules[MODULE]
         and trail.get('fullRegressionTests') == a.expected_tests and trail.get('fullRegressionVerificationSha256') == sha(a.full_regression_verification)
         and trail.get('sourceFileCount') == len(snapshot['files']) and trail.get('moduleCount') == len(modules), 'Earned chapter is not bound to exact current source/modules/full regression')
    need(trail.get('objectiveType') == 955 and trail.get('objectiveConsumed') is True and trail.get('rewardCopper') == 5000
         and trail.get('sourceRewardXP') == 0 and trail.get('canonicalEqualsFinalAlias') is True, 'Normal Q3 objective/reward/canonical result failed')
    final = trail.get('final', {})
    need(final.get('map') == '/Game/Maps/WadTown' and final.get('class') == 4 and final.get('slot') == 0
         and final.get('name') == 'Loop9 Priest?' and final.get('health', 0) > 0 and final.get('active_quest') == -1
         and final.get('result_quest') == 3 and final.get('succeeded') is True, 'Actual normal live Priest Town3 return failed')
    need(trail.get('normalRetryDiagnosticEnabled') is True and trail.get('recoveryEventsRequired') is False
         and trail.get('collapseEventRequired') is False and trail.get('recoveryFixClaimed') is False
         and trail.get('fullFreshShippingPairStillRequired') is True
         and trail.get('nativeGeometryWitnessReportKey') == 'last_recovery_geometry_rejoin', 'Optional observed-event/fresh-pair qualifications differ')
    full_logs = [row for row in regression['files'] if Path(row['path']).name == 'Native.log']
    need(len(full_logs) == 1, 'Full regression must pin exactly one actual native log')
    full_log = Path(full_logs[0]['path'])
    need(sha(full_log) == full_logs[0]['sha256'] == regression['log_sha256'], 'Actual matching full native log bytes differ')
    fixture = 'AAOriginal.WAD.Campaign.L12ActualScriptedCollapseRejoin'
    results = re.findall(r'Test Completed\. Result=\{([^}]+)\} Name=\{[^}]+\} Path=\{'+re.escape(fixture)+r'\}', full_log.read_text(encoding='utf-8-sig'))
    need(results == ['Success'], 'Matching current full suite lacks exact successful actual collapse/rejoin fixture')
    coverage = trail['separateCollapseFixtureCoverage']
    need(coverage['test'] == fixture and coverage['actualResult'] == 'Success' and coverage['nativeLogSha256'] == sha(full_log)
         and coverage['fullRegressionVerificationSha256'] == sha(a.full_regression_verification), 'Separate actual fixture coverage is not bound to this full suite')
    authored_fixture = 'AAOriginal.WAD.Campaign.L12ActualCollapseRejoinAuthoredTurn30Hz'
    authored_results = re.findall(r'Test Completed\. Result=\{([^}]+)\} Name=\{[^}]+\} Path=\{'+re.escape(authored_fixture)+r'\}', full_log.read_text(encoding='utf-8-sig'))
    need(authored_results == ['Success'], 'Matching current full suite lacks exact successful authored-turn30Hz actual support fixture')
    authored_coverage = trail['separateAuthoredTurnFixtureCoverage']
    need(authored_coverage['test'] == authored_fixture and authored_coverage['actualResult'] == 'Success'
         and authored_coverage['nativeLogSha256'] == sha(full_log)
         and authored_coverage['fullRegressionVerificationSha256'] == sha(a.full_regression_verification), 'Authored-turn fixture coverage must bind the same exact current full448+ suite')
    files = {row['archive']: row for row in trail['files']}
    need(len(files) == len(trail['files']), 'Duplicate earned recovery archive rows')
    trail_records = []
    required = [('VerifyProducer.py.gz', 'RecoveryTrail-VerifyProducer.py'), ('AcceptanceSchema.json.gz', 'RecoveryTrail-AcceptanceSchema.json'),
                ('OneClassArchiveCommon.py.gz', 'RecoveryTrail-Common.py'), ('ConsumedTaggedSaveCodec.py.gz', 'RecoveryTrail-TaggedSaveCodec.py'),
                ('Evidence-L12-recovery.json.gz', 'L12-recovery.json'), ('NativeLog.log.gz', 'RecoveryTrail-Native.log'),
                ('ReviewDamage.jsonl.gz', 'RecoveryTrail-Damage.jsonl'), ('FullRegression-Native.log.gz', 'RequiredPreBuildFullRegression-Native.log')]
    required += [(archive, name) for archive, name in [('Evidence-RecoveryGeometryRejoin.json.gz', 'RecoveryGeometryRejoin.json'),
                 ('Evidence-RecoveryGeometryRejoins.json.gz', 'RecoveryGeometryRejoins.json')] if archive in files]
    for archive, name in required:
        need(archive in files, 'Missing actual earned recovery native/producer archive: ' + archive)
        row = files[archive]; packed = (trail_path.parent / archive).read_bytes(); raw = gzip.decompress(packed)
        need(hashlib.sha256(packed).hexdigest() == row['archiveSha256'] and hashlib.sha256(raw).hexdigest() == row['sha256']
             and len(raw) == row['bytes'] and Path(row['source']).read_bytes() == raw, 'Earned native archive/raw binding changed: ' + archive)
        trail_records.append((Path(row['source']), name))
    need(files['AcceptanceSchema.json.gz']['sha256'] == trail['acceptanceSchemaSha256']
         and files['FullRegression-Native.log.gz']['sha256'] == sha(full_log)
         and files['Evidence-L12-recovery.json.gz']['sha256'] == trail['retryReportSha256'], 'Schema/full-log/retry-report binding differs')
    contract_path = ROOT / 'Saved/AgentWork/verify_earned_priest_l12_recovery03.py'
    need(sha(contract_path) == files['VerifyProducer.py.gz']['sha256'], 'Actual earned contract producer changed since acceptance')
    spec = importlib.util.spec_from_file_location('rc26_earned_contract', contract_path)
    contract = importlib.util.module_from_spec(spec); spec.loader.exec_module(contract)
    need(sha(Path(contract.c.__file__)) == files['OneClassArchiveCommon.py.gz']['sha256']
         and sha(contract.CODEC) == files['ConsumedTaggedSaveCodec.py.gz']['sha256'], 'Actual consumed contract dependencies changed')
    report = read(Path(files['Evidence-L12-recovery.json.gz']['source']))
    need(isinstance(report.get('geometry_rejoins'), list), 'Current retained geometry_rejoins aggregate is required even when empty')
    retained = report['geometry_rejoins']; retry_indices = [event['retry_event_index'] for event in retained]
    need(all(type(index) is int and 0 <= index < len(report['events']) for index in retry_indices)
         and retry_indices == sorted(set(retry_indices)), 'Retained collapse witnesses must be uniquely keyed to actual retry events')
    aggregate_path = trail_path.parent / 'RecoveryGeometryRejoins.json'
    if retained:
        need(aggregate_path.is_file() and read(aggregate_path)['geometry_rejoins'] == retained, 'Standalone retained geometry aggregate differs from actual retry report')
    if aggregate_path.is_file():
        need(read(aggregate_path)['geometry_rejoins'] == retained, 'Standalone geometry aggregate differs even when empty')
    observed = contract.recovery_check(report, [json.loads(line) for line in Path(files['ReviewDamage.jsonl.gz']['source']).read_text(encoding='utf-8-sig').splitlines() if line], Path(files['NativeLog.log.gz']['source']).read_text(encoding='utf-8-sig'))
    geometry = contract.geometry_check(report, trail_path.parent)
    need(observed == trail['actualRecoveryObservations'] and geometry == trail['collapseGeometryObservations'], 'Actual native recovery/collapse observations differ from independent contract')
    need(trail['actualRecoveryExercised'] is observed['anyCompletedRecoveryObserved']
         and trail['actualCollapseRejoinExercised'] is geometry['anyCollapseObserved'], 'Optional runtime coverage must match actual observed events')
    need(geometry['fixedMinus120AnchorPlaneRequired'] is False and geometry['admissionAndRefusalDiagnosticsAreGeometryEvents'] is False,
         'Admission/refusal telemetry cannot claim retired spans or a fixed source-floor plane')
    for event in geometry['events']:
        need(event['unchangedOriginal3DAnchorNativeSupportObserved'] is True and event['ordinaryMixedFootprintSupportObserved'] is True
             and event['fixedMinus120AnchorPlaneRequired'] is False, 'Observed completion lacks actual unchanged-anchor native source-floor support')
    need(geometry['eventRequired'] is False and geometry['eventCount'] == len(geometry['events'])
         and geometry['allObservedEventsWitnessed'] is True and geometry['allRetiredOldSpansExplicitlyNotVisited'] is True
         and geometry['allObservedUnchangedAnchorsPhysicallyReached'] is True, 'Observed old-span retirement/unchanged anchor contract failed')
    historical_snapshot_path = BASE / 'Editor88-SourceInputs.json'
    historical_snapshot = read(historical_snapshot_path)
    history = []
    records = [(snapshot_path, 'ChosenEditorSnapshot.json'), (a.full_regression_verification, 'RequiredFullRegression-Verification.json'),
               (trail_path, 'RequiredRecoveryTrail-Acceptance.json'), (historical_snapshot_path, 'HistoricalSource88-Snapshot.json')] + trail_records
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
    body105_path = BASE / 'EarnedPriestL12Body01/Acceptance.json'
    source105_path = BASE / 'Editor105-SourceInputs.json'; source105 = read(source105_path)
    body105 = read(body105_path)
    need(body105.get('passed') is True and body105.get('complete') is True and body105.get('bodyOnly') is True
         and body105.get('coldSerializedState') is True and body105.get('originalRetryMemoryRestored') is False
         and body105.get('fullQuestAcceptanceClaimed') is False and body105.get('freshCampaignClaimed') is False
         and body105.get('sourceFailedPriest15RemainsFailed') is True and body105.get('originalSavesPreserved') is True
         and body105.get('declaredEditorSnapshotLabel') == 'Editor105' and body105.get('sourceSnapshotSha256') == sha(source105_path)
         and body105.get('recordedLoadedModuleSha256') == source105['modules'][MODULE].lower(), 'Historical Source105 body-only proof binding failed')
    records += [(body105_path, 'HistoricalSource105-RecoveryBody-Acceptance.json'), (source105_path, 'HistoricalSource105-Snapshot.json')]
    builder = ROOT / 'tools/release/BuildWindowsRelease.ps1'
    text = builder.read_text(encoding='utf-8-sig')
    need("'-UbtArgs=-NoUBA -MaxParallelActions=4'" in text and "'-NoUBA'" in text, 'Release builder reviewed NoUBA/concurrency flags changed')
    result = {'schema': 2, 'candidate': 'RC26', 'passed': True, 'preparedUtc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
              'editorLabel': a.editor_label, 'recoveryTrailVerification': str(trail_path.resolve()), 'recoveryTrailAcceptanceSha256': sha(trail_path), 'recoveryTrailSchemaImplemented': True, 'recoveryTrailLinkedByExactPreBuildSnapshotAndModule': True, 'earnedRecoveryVerifierVersion': 3, 'sourceFailedPriest17RemainsFailed': True, 'equivalentPriest17SourceProfilePreserved': True, 'separateCollapseFixtureCoverage': coverage, 'separateAuthoredTurnFixtureCoverage': authored_coverage, 'actualRecoveryExercised': trail['actualRecoveryExercised'], 'actualCollapseRejoinExercised': trail['actualCollapseRejoinExercised'], 'recoveryFixClaimed': False, 'fullRegressionVerification': str(a.full_regression_verification.resolve()),
              'fullRegressionTests': a.expected_tests, 'finalFullRegressionRequired': True, 'earlierRegressionWaiverUsed': False,
              'sourceSnapshotSha256': sha(snapshot_path), 'moduleHashes': modules, 'sourceFilesVerified': len(snapshot['files']), 'preBuildEvidenceOnly': True, 'postBuildRelinkSnapshotAndFullRegressionRequired': True, 'sourceOnlyPostBuildCheck': a.source_only,
              'builderSha256': sha(builder), 'NoUBAAndMaxParallelActions4Verified': True, 'historicalSource88Proofs': history, 'historicalSource105RecoveryBody': {'name': 'EarnedPriestL12Body01', 'editorLabel': 'Editor105', 'acceptanceSha256': sha(body105_path), 'sourceSnapshotSha256': sha(source105_path), 'currentModuleCoverageClaimed': False, 'scope': 'Historical cold serialized local body corridor only; no current RecoveryTrail, restored retry memory, full quest or fresh coverage claimed'}, 'historicalSource101Proofs': history101, 'historicalSource101SnapshotSha256': sha(source101_path), 'historicalSource101ProofsClaimCurrentModuleCoverage': False, 'historicalSource93L12': {'name': 'EarnedPaladinL12Pursuit03', 'editorLabel': 'Editor93', 'acceptanceSha256': sha(l12_history_path), 'sourceSnapshotSha256': sha(l12_snapshot_path), 'currentModuleCoverageClaimed': False},
              'historicalSource95L74': {'name': 'EarnedPaladinL74Door01', 'editorLabel': 'Editor95', 'acceptanceSha256': sha(l74_history_path), 'sourceSnapshotSha256': sha(l74_snapshot_path), 'currentModuleCoverageClaimed': False},
              'historicalProofsClaimCurrentModuleCoverage': False, 'repairScope': 'Current v03 cold earned Priest16 L12 chapter through normal Town3 plus matching successful actual scripted collapse/rejoin and authored-turn30Hz native fixtures. Anchor support comes from actual physical source-floor support at the immutable original point; different supported source floors are permitted within existing44-unit mixed-footprint checks, with no fixed anchor height or weakened drop-volume check. Actual runtime recovery/collapse events are observational and need not occur; any observed event must satisfy retained native retirement/fall/unchanged anchor contract. Source105 body-only proof is historical only', 'historicalL12CurrentModuleCoverageClaimed': False, 'destruction03Scope': 'Prior accepted history only; no current-module or fresh campaign coverage claimed.',
              'inputs': [{'path': str(path.resolve()), 'archive': name, 'sha256': sha(path)} for path, name in records],
              'freshCandidateCampaignsStillRequired': True, 'freshCandidateReloadsStillRequired': True,
              'requiredFinalFreshCampaigns': [{'name': 'Paladin16', 'class': 8, 'all30CurrentSourceMapsRequired': True, 'reloadRequired': True, 'status': 'pending'},
                                              {'name': 'Priest18', 'class': 4, 'all30CurrentSourceMapsRequired': True, 'reloadRequired': True, 'status': 'pending'}],
              'priorFailedFreshCampaignsRemainFailed': True, 'installed': False, 'published': False}
    if a.output:
        need(a.output.parent.is_dir() and not a.output.exists() and all(not (a.output.parent / name).exists() for _, name in records), 'Exclusive RC26 ledger outputs exist or parent missing')
        for path, name in records:
            with (a.output.parent / name).open('xb') as stream:
                stream.write(path.read_bytes())
        with a.output.open('x', encoding='utf-8') as stream:
            json.dump(result, stream, indent=2)
            stream.write('\n')
    print(json.dumps(result))

if __name__ == '__main__':
    main()
