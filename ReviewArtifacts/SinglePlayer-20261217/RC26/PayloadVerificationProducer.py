import argparse
import datetime
import gzip
import hashlib
import json
import importlib.util
import re
import sys
from types import SimpleNamespace
sys.dont_write_bytecode=True
from pathlib import Path

root = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser()
parser.add_argument('--postbuild-editor-label', required=True)
parser.add_argument('--postbuild-regression-verification', required=True, type=Path)
parser.add_argument('--expected-tests', required=True, type=int)
parser.add_argument('--package-only', action='store_true')
args = parser.parse_args()
candidate = Path('M:/CodexScratch/UnrealAA/SinglePlayer-20261217-RC26')
package = candidate / 'Package-v0.04/Windows'
proof = root / 'ReviewArtifacts/SinglePlayer-20261217/RC26'
def sha(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(8 * 1024 * 1024), b''):
            digest.update(block)
    return digest.hexdigest()

build_invocation = json.loads((proof / 'BuildInvocation.json').read_text(encoding='utf-8-sig'))
inputs = json.loads((proof / 'BuildInputs.json').read_text(encoding='utf-8-sig'))
assert inputs['passed'] is True and inputs['finalFullRegressionRequired'] is True and inputs['earlierRegressionWaiverUsed'] is False
assert sha(proof / 'BuildInputs.json') == build_invocation['buildInputsSha256']
assert inputs['schema'] == 2 and inputs['candidate'] == 'RC26'
assert inputs['editorLabel'] == build_invocation['editorLabel']
assert inputs['fullRegressionTests'] == build_invocation['expectedRegressionCount'] and inputs['fullRegressionTests'] >= 448
assert Path(inputs['recoveryTrailVerification']).resolve() == Path(build_invocation['requiredRecoveryTrailVerification']).resolve()
assert build_invocation['historicalSource101ProofsOnly'] is True
assert Path(inputs['fullRegressionVerification']).resolve() == Path(build_invocation['finalFullRegressionVerification']).resolve()
assert build_invocation['historicalSource88ProofsOnly'] is True
assert build_invocation['freshPaladin16AndPriest18All30AndReloadsStillRequired'] is True
assert inputs['historicalProofsClaimCurrentModuleCoverage'] is False
assert inputs['historicalL12CurrentModuleCoverageClaimed'] is False and inputs['preBuildEvidenceOnly'] is True
assert inputs['postBuildRelinkSnapshotAndFullRegressionRequired'] is True
assert inputs['freshCandidateCampaignsStillRequired'] is True and inputs['freshCandidateReloadsStillRequired'] is True
assert inputs['priorFailedFreshCampaignsRemainFailed'] is True
assert {row['name'] for row in inputs['requiredFinalFreshCampaigns']} == {'Paladin16', 'Priest18'}
assert all(row['all30CurrentSourceMapsRequired'] is True and row['reloadRequired'] is True and row['status'] == 'pending' for row in inputs['requiredFinalFreshCampaigns'])
assert {row['name'] for row in inputs['historicalSource88Proofs']} == {'EarnedPaladinL44Footprint01', 'EarnedPaladinL73Headroom03'}
assert all(row['editorLabel'] == 'Editor88' and row['currentModuleCoverageClaimed'] is False for row in inputs['historicalSource88Proofs'])
for row in inputs['inputs']:
    assert sha(proof / row['archive']) == row['sha256'], row['archive']
assert sha(proof / 'BuildProducer.ps1') == build_invocation['producerSha256']
assert sha(proof / 'InputGateProducer.py') == build_invocation['inputGateSha256']
assert sha(proof / 'Consumed-BuildWindowsRelease.ps1') == build_invocation['builderSha256'] == inputs['builderSha256']
snapshot = json.loads((proof / 'ChosenEditorSnapshot.json').read_text(encoding='utf-8-sig'))
assert sha(proof / 'ChosenEditorSnapshot.json') == inputs['sourceSnapshotSha256']
assert {k: v.lower() for k, v in snapshot['modules'].items()} == inputs['moduleHashes']
regression = json.loads((proof / 'RequiredFullRegression-Verification.json').read_text(encoding='utf-8-sig'))
assert regression['passed'] is True and regression['complete'] is True and regression['native_exit_code'] == 0 and regression['native_crash'] is False
assert regression['tests_passed'] == inputs['fullRegressionTests'] and regression['source_snapshot_sha256'] == inputs['sourceSnapshotSha256']
assert {k: v.lower() for k, v in regression['module_hashes'].items()} == inputs['moduleHashes']
trail = json.loads((proof / 'RequiredRecoveryTrail-Acceptance.json').read_text(encoding='utf-8-sig'))
assert sha(proof / 'RequiredRecoveryTrail-Acceptance.json') == inputs['recoveryTrailAcceptanceSha256']
def need(ok, message):
    if not ok:
        raise ValueError(message)
def read(path):
    return json.loads(Path(path).read_text(encoding='utf-8-sig'))
ROOT = root
MODULE = 'Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll'
modules = inputs['moduleHashes']
snapshot_path = proof / 'ChosenEditorSnapshot.json'
trail_path = Path(inputs['recoveryTrailVerification'])
need(sha(trail_path) == inputs['recoveryTrailAcceptanceSha256'], 'Original current earned acceptance changed after frozen input capture')
a = SimpleNamespace(editor_label=inputs['editorLabel'], expected_tests=inputs['fullRegressionTests'], full_regression_verification=proof / 'RequiredFullRegression-Verification.json')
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
assert inputs['historicalSource105RecoveryBody']['currentModuleCoverageClaimed'] is False
assert sha(proof / 'HistoricalSource105-RecoveryBody-Acceptance.json') == inputs['historicalSource105RecoveryBody']['acceptanceSha256']
assert sha(proof / 'HistoricalSource105-Snapshot.json') == inputs['historicalSource105RecoveryBody']['sourceSnapshotSha256']
for row in inputs['historicalSource88Proofs']:
    assert sha(proof / row['archive']) == row['sha256']
    assert row['sourceSnapshotSha256'] == sha(proof / 'HistoricalSource88-Snapshot.json')
assert inputs['historicalSource101ProofsClaimCurrentModuleCoverage'] is False
assert sha(proof / 'HistoricalSource101-Snapshot.json') == inputs['historicalSource101SnapshotSha256']
assert {row['name'] for row in inputs['historicalSource101Proofs']} == {'EarnedPaladinL73Landing02', 'EarnedPriestL51Retrace03'}
for row in inputs['historicalSource101Proofs']:
    assert row['editorLabel'] == 'Editor101' and row['currentModuleCoverageClaimed'] is False
    assert sha(proof / row['archive']) == row['sha256']
import re
assert re.fullmatch(r'Editor[1-9][0-9]*', args.postbuild_editor_label)
assert args.expected_tests >= 448 and args.expected_tests == inputs['fullRegressionTests']
post_snapshot_path = root / 'ReviewArtifacts/SinglePlayer-20261217' / (args.postbuild_editor_label + '-SourceInputs.json')
post_snapshot = json.loads(post_snapshot_path.read_text(encoding='utf-8-sig'))
post_regression = json.loads(args.postbuild_regression_verification.read_text(encoding='utf-8-sig'))
assert post_snapshot['files'] == snapshot['files']
source_prefix = 'Plugins/AmuletsAndArmorPort/Source/'
assert {path.relative_to(root).as_posix() for path in (root / source_prefix).rglob('*') if path.is_file()} == {rel for rel in snapshot['files'] if rel.startswith(source_prefix)}
assert set(post_snapshot['modules']) == set(snapshot['modules'])
for rel, pin in post_snapshot['files'].items():
    assert sha(root / rel) == pin.lower(), rel
for rel, pin in post_snapshot['modules'].items():
    assert sha(root / rel) == pin.lower(), rel
assert post_regression['passed'] is True and post_regression['complete'] is True
assert post_regression['native_exit_code'] == 0 and post_regression['native_crash'] is False
assert post_regression['tests_passed'] == args.expected_tests
assert post_regression['source_snapshot_sha256'] == sha(post_snapshot_path)
assert {k: v.lower() for k, v in post_regression['module_hashes'].items()} == {k: v.lower() for k, v in post_snapshot['modules'].items()}
post_full_logs = [row for row in post_regression['files'] if Path(row['path']).name == 'Native.log']
assert len(post_full_logs) == 1
post_full_log = Path(post_full_logs[0]['path'])
assert sha(post_full_log) == post_full_logs[0]['sha256'] == post_regression['log_sha256']
assert re.findall(r'Test Completed\. Result=\{([^}]+)\} Name=\{[^}]+\} Path=\{'+re.escape(fixture)+r'\}', post_full_log.read_text(encoding='utf-8-sig')) == ['Success']
assert re.findall(r'Test Completed\. Result=\{([^}]+)\} Name=\{[^}]+\} Path=\{'+re.escape(authored_fixture)+r'\}', post_full_log.read_text(encoding='utf-8-sig')) == ['Success']

assert sha(proof / 'HistoricalSource93-L12Pursuit03-Acceptance.json') == inputs['historicalSource93L12']['acceptanceSha256']
assert sha(proof / 'HistoricalSource93-Snapshot.json') == inputs['historicalSource93L12']['sourceSnapshotSha256']
assert inputs['historicalSource93L12']['currentModuleCoverageClaimed'] is False
assert inputs['historicalSource95L74']['currentModuleCoverageClaimed'] is False
assert sha(proof / 'HistoricalSource95-L74Door01-Acceptance.json') == inputs['historicalSource95L74']['acceptanceSha256']
assert sha(proof / 'HistoricalSource95-Snapshot.json') == inputs['historicalSource95L74']['sourceSnapshotSha256']
metadata = json.loads((package / 'ReleaseBuild.json').read_text(encoding='utf-8-sig'))
assert metadata['version'] == '0.04' and metadata['configuration'] == 'Shipping' and metadata['platform'] == 'Win64'
assert metadata['sourceCommit'] == json.loads((proof / 'BuildInvocation.json').read_text(encoding='utf-8-sig'))['sourceCommit'] and metadata['rehearsal'] is False
expected = {}
for row in (package / 'SHA256SUMS.txt').read_text().splitlines():
    digest, relative = row.split(' *', 1)
    file = (package / relative).resolve()
    assert file.is_relative_to(package.resolve()) and file.is_file()
    assert relative not in expected
    assert sha(file) == digest.lower(), relative
    expected[relative.replace('\\', '/')] = digest.lower()
actual = {str(file.relative_to(package)).replace('\\', '/') for file in package.rglob('*') if file.is_file()}
assert actual == set(expected) | {'SHA256SUMS.txt'}
installer = candidate / 'Installer/AmuletsAndArmor-Setup-v0.04.exe'
installer_sha = None if args.package_only else sha(installer)
if not args.package_only:
    build_result = json.loads((proof / 'BuildResult.json').read_text(encoding='utf-8-sig'))
    assert build_result['passed'] is True and build_result['sourceCommit'] == metadata['sourceCommit']
    assert build_result['buildCookInstallerOnly'] is True and build_result['unchangedPrebuildSourceHashesVerified'] is True
    assert build_result['postBuildEditorRelinkVerificationPending'] is True
    assert post_snapshot['head'] == metadata['sourceCommit']
    assert build_result['bytes'] == installer.stat().st_size and build_result['sha256'] == installer_sha
    assert installer.with_suffix('.exe.sha256').read_text().split()[0].lower() == installer_sha
for name in ([] if args.package_only else ['Build.log', 'Prior-Build.log']):
    file = proof / name
    if file.exists():
        with (proof / (name + '.gz')).open('xb') as output:
            output.write(gzip.compress(file.read_bytes(), mtime=0))
result = {'passed': True, 'verifiedUtc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
          'releaseBuild': metadata, 'actualFinalEditorLabel': args.postbuild_editor_label, 'preBuildEditorLabel': inputs['editorLabel'], 'postBuildFullRegressionVerified': True, 'postBuildSourceSnapshotSha256': sha(post_snapshot_path), 'postBuildModuleHashes': post_snapshot['modules'], 'postBuildFullRegressionSha256': sha(args.postbuild_regression_verification), 'postBuildCollapseFixtureNativeLogSha256': sha(post_full_log), 'recoveryTrailPostBuildModuleCoverageClaimed': False, 'recoveryTrailSchemaImplemented': True, 'recoveryTrailScope': 'Actual cold earned L12 chapter only; observed retry/collapse events validated without requiring or inventing one; no original retry memory/fresh coverage claim', 'separateCollapseFixtureCoverage': coverage, 'separateAuthoredTurnFixtureCoverage': authored_coverage, 'actualRecoveryExercised': trail['actualRecoveryExercised'], 'actualCollapseRejoinExercised': trail['actualCollapseRejoinExercised'], 'recoveryFixClaimed': False, 'requiredRecoveryTrailVerification': inputs['recoveryTrailVerification'], 'recoveryTrailAcceptanceSha256': inputs['recoveryTrailAcceptanceSha256'], 'historicalSource105RecoveryBody': inputs['historicalSource105RecoveryBody'], 'historicalSource101Proofs': inputs['historicalSource101Proofs'], 'historicalSource101ProofsClaimCurrentModuleCoverage': False, 'historicalSource93L12': inputs['historicalSource93L12'], 'historicalSource95L74': inputs['historicalSource95L74'], 'historicalL12CurrentModuleCoverageClaimed': False, 'historicalSource88Proofs': inputs['historicalSource88Proofs'], 'historicalProofsClaimCurrentModuleCoverage': False, 'repairScope': inputs['repairScope'], 'freshCandidateReloadsStillRequired': True, 'requiredFinalFreshCampaigns': inputs['requiredFinalFreshCampaigns'], 'priorFailedFreshCampaignsRemainFailed': True, 'actualFullRegressionCount': args.expected_tests, 'buildInputsSha256': sha(proof / 'BuildInputs.json'), 'freshClassCampaignsStillRequired': True, 'packageOnly': args.package_only, 'packageRoot': str(package), 'payloadFilesChecked': len(expected),
          'installer': str(installer), 'installerBytes': None if args.package_only else installer.stat().st_size, 'installerSha256': installer_sha,
          'executableSha256': sha(package / 'UnrealAA/Binaries/Win64/UnrealAA-Win64-Shipping.exe'),
          'payloadHashes': expected, 'installed': False, 'published': False}
if not args.package_only:
    for source, name in [(post_snapshot_path, 'PostBuildEditorSnapshot.json'), (args.postbuild_regression_verification, 'PostBuildFullRegression-Verification.json'), (post_full_log, 'PostBuildFullRegression-Native.log')]:
        with (proof / name).open('xb') as output:
            output.write(source.read_bytes())
        assert sha(proof / name) == sha(source)
    result['buildResultSha256'] = sha(proof / 'BuildResult.json')
producer_path = proof / ('PayloadPreflightProducer.py' if args.package_only else 'PayloadVerificationProducer.py')
with producer_path.open('xb') as output:
    output.write(Path(__file__).read_bytes())
result['payloadVerifierProducerSha256'] = sha(producer_path)
with (proof / ('PayloadPreflight.json' if args.package_only else 'PayloadVerification.json')).open('x', encoding='utf-8') as output:
    json.dump(result, output, indent=2)
print(json.dumps({key: value for key, value in result.items() if key not in ['payloadHashes', 'releaseBuild']}, indent=2))
