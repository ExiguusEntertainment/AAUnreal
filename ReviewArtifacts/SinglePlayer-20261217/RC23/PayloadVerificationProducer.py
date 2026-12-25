import argparse
import datetime
import gzip
import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser()
parser.add_argument('--postbuild-editor-label', required=True)
parser.add_argument('--postbuild-regression-verification', required=True, type=Path)
parser.add_argument('--expected-tests', required=True, type=int)
parser.add_argument('--package-only', action='store_true')
args = parser.parse_args()
candidate = Path('M:/CodexScratch/UnrealAA/SinglePlayer-20261217-RC23')
package = candidate / 'Package-v0.04/Windows'
proof = root / 'ReviewArtifacts/SinglePlayer-20261217/RC23'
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
assert inputs['schema'] == 2 and inputs['candidate'] == 'RC23'
assert inputs['editorLabel'] == build_invocation['editorLabel']
assert inputs['fullRegressionTests'] == build_invocation['expectedRegressionCount'] and inputs['fullRegressionTests'] >= 442
assert inputs['earnedL73LinkedByExactFinalSnapshotAndModule'] is True
assert Path(inputs['earnedL73Verification']).resolve() == Path(build_invocation['requiredEarnedL73Verification']).resolve()
assert Path(inputs['fullRegressionVerification']).resolve() == Path(build_invocation['finalFullRegressionVerification']).resolve()
assert build_invocation['historicalSource88ProofsOnly'] is True
assert build_invocation['freshPaladin14AndPriest15All30AndReloadsStillRequired'] is True
assert inputs['historicalProofsClaimCurrentModuleCoverage'] is False
assert inputs['historicalL12CurrentModuleCoverageClaimed'] is False and inputs['preBuildEvidenceOnly'] is True
assert inputs['postBuildRelinkSnapshotAndFullRegressionRequired'] is True
assert inputs['freshCandidateCampaignsStillRequired'] is True and inputs['freshCandidateReloadsStillRequired'] is True
assert inputs['priorFailedFreshCampaignsRemainFailed'] is True
assert {row['name'] for row in inputs['requiredFinalFreshCampaigns']} == {'Paladin14', 'Priest15'}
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
l73 = json.loads((proof / 'RequiredEarnedL73-Acceptance.json').read_text(encoding='utf-8-sig'))
assert sha(proof / 'RequiredEarnedL73-Acceptance.json') == inputs['earnedL73AcceptanceSha256']
assert l73['sourceSnapshotSha256'] == inputs['sourceSnapshotSha256'] and l73['declaredEditorSnapshotLabel'] == inputs['editorLabel']
assert l73['recordedLoadedModuleSha256'] == inputs['moduleHashes']['Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll']
assert l73['passed'] is True and l73['complete'] is True and l73['freshCampaignClaimed'] is False and l73['originalSavesPreserved'] is True
assert l73['sourceFailedPaladin13RemainsFailed'] is True and l73['nativeExitCode'] == 0
assert l73['sourceAlias'] == 'NativeWadCampaignL73Review' and l73['sourceAliasSha256'] == '7c493d11396e53089ce92c45bba4f9bd5f65b8a72fdb842bafd1cc968bce08c6'
assert l73['objectiveType'] == 918 and l73['objectiveConsumed'] is True and l73['rewardCopper'] == 7500 and l73['sourceRewardXP'] == 0
assert l73['objectiveUsedNormally'] is True and isinstance(l73['wandDamageObserved'], (int, float)) and not isinstance(l73['wandDamageObserved'], bool) and l73['wandDamageObserved'] > 0
assert l73['final']['map'] == '/Game/Maps/WadTown' and l73['final']['class'] == 8 and l73['final']['health'] > 0
assert l73['final']['active_quest'] == -1 and l73['final']['result_quest'] == 5 and l73['final']['succeeded'] is True
for row in inputs['historicalSource88Proofs']:
    assert sha(proof / row['archive']) == row['sha256']
    assert row['sourceSnapshotSha256'] == sha(proof / 'HistoricalSource88-Snapshot.json')
priest = json.loads((proof / 'RequiredEarnedPriestL51-Acceptance.json').read_text(encoding='utf-8-sig'))
assert Path(inputs['earnedPriestL51Verification']).resolve() == Path(build_invocation['requiredEarnedPriestL51Verification']).resolve()
assert sha(proof / 'RequiredEarnedPriestL51-Acceptance.json') == inputs['earnedPriestL51AcceptanceSha256']
assert inputs['earnedPriestL51LinkedByExactPreBuildSnapshotAndModule'] is True
assert inputs['bothEarnedProofsShareExactPreBuildSnapshotAndModule'] is True
assert priest['passed'] is True and priest['complete'] is True and priest['freshCampaignClaimed'] is False
assert priest['sourceFailedPriest14RemainsFailed'] is True and priest['originalSavesPreserved'] is True and priest['nativeExitCode'] == 0
assert priest['sourceAlias'] == 'NativeWadCampaignL51Review' and priest['sourceAliasSha256'] == 'ba52393efd188706fad6a515fbd00461bb4f8bd8ec99fe979073d3c2e7990011'
assert priest['declaredEditorSnapshotLabel'] == inputs['editorLabel'] and priest['sourceSnapshotSha256'] == inputs['sourceSnapshotSha256']
assert priest['recordedLoadedModuleSha256'] == inputs['moduleHashes']['Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll']
assert priest['objectiveType'] == 380 and priest['objectiveConsumed'] is True and priest['rewardCopper'] == 3500 and priest['sourceRewardXP'] == 200000
assert priest['final']['map'] == '/Game/Maps/WadTown' and priest['final']['class'] == 4 and priest['final']['health'] > 0
assert priest['final']['active_quest'] == -1 and priest['final']['result_quest'] == 4 and priest['final']['succeeded'] is True
import re
assert re.fullmatch(r'Editor[1-9][0-9]*', args.postbuild_editor_label)
assert args.expected_tests >= 442 and args.expected_tests == inputs['fullRegressionTests']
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
          'releaseBuild': metadata, 'actualFinalEditorLabel': args.postbuild_editor_label, 'preBuildEditorLabel': inputs['editorLabel'], 'postBuildFullRegressionVerified': True, 'postBuildSourceSnapshotSha256': sha(post_snapshot_path), 'postBuildModuleHashes': post_snapshot['modules'], 'postBuildFullRegressionSha256': sha(args.postbuild_regression_verification), 'earnedL73PostBuildModuleCoverageClaimed': False, 'earnedPriestL51PostBuildModuleCoverageClaimed': False, 'bothEarnedProofsScope': 'Exact prebuild snapshot/module proofs; post-build source dictionary identical, no earned replay on relinked modules claimed', 'requiredEarnedPriestL51Verification': inputs['earnedPriestL51Verification'], 'earnedPriestL51AcceptanceSha256': inputs['earnedPriestL51AcceptanceSha256'], 'historicalSource93L12': inputs['historicalSource93L12'], 'historicalSource95L74': inputs['historicalSource95L74'], 'historicalL12CurrentModuleCoverageClaimed': False, 'requiredEarnedL73Verification': inputs['earnedL73Verification'], 'earnedL73AcceptanceSha256': inputs['earnedL73AcceptanceSha256'], 'historicalSource88Proofs': inputs['historicalSource88Proofs'], 'historicalProofsClaimCurrentModuleCoverage': False, 'repairScope': inputs['repairScope'], 'freshCandidateReloadsStillRequired': True, 'requiredFinalFreshCampaigns': inputs['requiredFinalFreshCampaigns'], 'priorFailedFreshCampaignsRemainFailed': True, 'actualFullRegressionCount': args.expected_tests, 'buildInputsSha256': sha(proof / 'BuildInputs.json'), 'freshClassCampaignsStillRequired': True, 'packageOnly': args.package_only, 'packageRoot': str(package), 'payloadFilesChecked': len(expected),
          'installer': str(installer), 'installerBytes': None if args.package_only else installer.stat().st_size, 'installerSha256': installer_sha,
          'executableSha256': sha(package / 'UnrealAA/Binaries/Win64/UnrealAA-Win64-Shipping.exe'),
          'payloadHashes': expected, 'installed': False, 'published': False}
if not args.package_only:
    for source, name in [(post_snapshot_path, 'PostBuildEditorSnapshot.json'), (args.postbuild_regression_verification, 'PostBuildFullRegression-Verification.json')]:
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
