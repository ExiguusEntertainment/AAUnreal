import argparse
import datetime
import gzip
import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser()
parser.add_argument('--package-only', action='store_true')
args = parser.parse_args()
candidate = Path('M:/CodexScratch/UnrealAA/SinglePlayer-20261217-RC20')
package = candidate / 'Package-v0.04/Windows'
proof = root / 'ReviewArtifacts/SinglePlayer-20261217/RC20'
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
assert inputs['editorLabel'] == build_invocation['editorLabel'] and inputs['earnedQ5Name'] == build_invocation['requiredEarnedQ5']
assert inputs['fullRegressionTests'] == build_invocation['expectedRegressionCount'] and inputs['fullRegressionTests'] >= 433
assert inputs['earnedProofsLinkedByExactFinalSnapshotAndModule'] is True
assert Path(inputs['earnedL44Verification']).resolve() == Path(build_invocation['requiredEarnedL44Verification']).resolve()
for row in inputs['inputs']:
    assert sha(proof / row['archive']) == row['sha256'], row['archive']
assert sha(proof / 'BuildProducer.ps1') == build_invocation['producerSha256']
assert sha(proof / 'InputGateProducer.py') == build_invocation['inputGateSha256']
assert sha(proof / 'Consumed-BuildWindowsRelease.ps1') == build_invocation['builderSha256'] == inputs['builderSha256']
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
    assert build_result['bytes'] == installer.stat().st_size and build_result['sha256'] == installer_sha
    assert installer.with_suffix('.exe.sha256').read_text().split()[0].lower() == installer_sha
for name in ([] if args.package_only else ['Build.log', 'Prior-Build.log']):
    file = proof / name
    if file.exists():
        with (proof / (name + '.gz')).open('xb') as output:
            output.write(gzip.compress(file.read_bytes(), mtime=0))
result = {'passed': True, 'verifiedUtc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
          'releaseBuild': metadata, 'actualFinalEditorLabel': inputs['editorLabel'], 'requiredEarnedQ5Name': inputs['earnedQ5Name'], 'requiredEarnedL44Verification': inputs['earnedL44Verification'], 'earnedL44AcceptanceSha256': inputs['earnedL44AcceptanceSha256'], 'earnedQ5AcceptanceSha256': inputs['earnedQ5AcceptanceSha256'], 'actualFullRegressionCount': inputs['fullRegressionTests'], 'buildInputsSha256': sha(proof / 'BuildInputs.json'), 'freshClassCampaignsStillRequired': True, 'packageOnly': args.package_only, 'packageRoot': str(package), 'payloadFilesChecked': len(expected),
          'installer': str(installer), 'installerBytes': None if args.package_only else installer.stat().st_size, 'installerSha256': installer_sha,
          'executableSha256': sha(package / 'UnrealAA/Binaries/Win64/UnrealAA-Win64-Shipping.exe'),
          'payloadHashes': expected, 'installed': False, 'published': False}
producer_path = proof / ('PayloadPreflightProducer.py' if args.package_only else 'PayloadVerificationProducer.py')
with producer_path.open('xb') as output:
    output.write(Path(__file__).read_bytes())
result['payloadVerifierProducerSha256'] = sha(producer_path)
with (proof / ('PayloadPreflight.json' if args.package_only else 'PayloadVerification.json')).open('x', encoding='utf-8') as output:
    json.dump(result, output, indent=2)
print(json.dumps({key: value for key, value in result.items() if key not in ['payloadHashes', 'releaseBuild']}, indent=2))
