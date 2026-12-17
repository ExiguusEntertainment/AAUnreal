#!/usr/bin/env python3
"""Verify the eight final Shipping rehearsals and the separate installer. Does not launch Unreal."""
import argparse
import base64
import hashlib
import json
import math
from pathlib import Path
import re
import struct
import sys

COMMIT = '9848fe4adfc4a1bfd2a5ad5aec47cd909cb8d093'
CASES = {
 'ShippingCharacterFinal01': 'characterpath',
 'ShippingCharacterReloadFinal01': 'characterreload',
 'ShippingPriestFinal02': 'loop13reload',
 'ShippingPaladinFinal01': 'loop13reload',
 'ShippingPaletteSurfaceFinal01': 'reservedpalette',
 'ShippingPaletteSpriteFinal01': 'reservedpalette',
 'ShippingWandImpactsFinal01': 'wandimpacts',
 'ShippingSourcePickingFinal01': 'sourcepicking',
}

class Rejected(Exception):
    pass

class Verification:
    def __init__(self):
        self.inputs = {}
        self.signatures = {}
    def require(self, value, message):
        if not value:
            raise Rejected(message)
    def data(self, path):
        path = Path(path).resolve(strict=True)
        content = path.read_bytes()
        digest = hashlib.sha256(content).hexdigest()
        key = str(path)
        if key in self.inputs:
            self.require(self.inputs[key]['sha256'] == digest, f'Input changed: {path}')
        self.inputs[key] = {'sha256': digest, 'bytes': len(content)}
        stat = path.stat(); self.signatures[key] = (stat.st_size, stat.st_mtime_ns)
        return content
    def sha(self, path):
        path = Path(path).resolve(strict=True); key = str(path); before = path.stat()
        signature = (before.st_size, before.st_mtime_ns)
        if key in self.inputs:
            self.require(self.signatures[key] == signature, f'Input changed: {path}')
            return self.inputs[key]['sha256']
        digest = hashlib.sha256()
        with path.open('rb') as source:
            for chunk in iter(lambda: source.read(1024*1024), b''):
                digest.update(chunk)
        after = path.stat()
        self.require(signature == (after.st_size, after.st_mtime_ns), f'Input changed while hashing: {path}')
        self.inputs[key] = {'sha256': digest.hexdigest(), 'bytes': before.st_size}
        self.signatures[key] = signature
        return digest.hexdigest()
    def json(self, path):
        return json.loads(self.data(path).decode('utf-8-sig'))
    def text(self, path):
        content = self.data(path)
        encoding = 'utf-16' if content[:2] in (b'\xff\xfe', b'\xfe\xff') else 'utf-8-sig'
        return content.decode(encoding)
    def samepath(self, a, b):
        return str(Path(a).resolve()).casefold() == str(Path(b).resolve()).casefold()
    def flags(self, obj, keys, context):
        for key in keys:
            self.require(obj.get(key) is True, f'{context}: missing or false {key}')
    def png(self, path, expected=None):
        content = self.data(path)
        self.require(content[:8] == b'\x89PNG\r\n\x1a\n' and content[12:16] == b'IHDR', f'Invalid PNG: {path}')
        width, height = struct.unpack('>II', content[16:24])
        self.require(width >= 32 and height >= 32, f'Unexpected PNG dimensions: {path}')
        if expected is not None:
            self.require((width, height) == expected, f'Unexpected source-scaled PNG dimensions: {path}')
    def emptyerror(self, obj, field, context):
        self.require(field in obj and obj[field] == '', f'{context}: missing/nonempty {field}')
    def finite(self, value):
        return isinstance(value, (int, float)) and not isinstance(value, bool) and math.isfinite(value)


def verify(args):
    v = Verification()
    proof = args.proof.resolve(strict=True)
    build = v.json(args.build_record)
    v.require(build.get('source_commit') == COMMIT, 'Final build source commit mismatch/missing')
    package = Path(build['package_root']).resolve(strict=True)
    v.require(v.samepath(package, args.package_root), 'Build record belongs to another package')
    release = v.json(package / 'ReleaseBuild.json')
    v.require(release.get('sourceCommit') == COMMIT and release.get('configuration') == 'Shipping'
              and release.get('platform') == 'Win64' and release.get('version') == '0.03', 'ReleaseBuild provenance mismatch')
    native_relative = Path('UnrealAA/Binaries/Win64/UnrealAA-Win64-Shipping.exe')
    native_hash = v.sha(package / native_relative)
    v.require(str(build.get('native_executable_sha256', '')).lower() == native_hash, 'Build-record native executable hash mismatch')
    uat = v.text(build['build_log'])
    v.require('BuildCookRun' in uat and ('BUILD SUCCESSFUL' in uat or 'AutomationTool exiting with ExitCode=0' in uat), 'No successful actual UAT BuildCookRun witness')
    inno = v.text(build['inno_log'])
    v.require(re.search(r'Successful compile', inno, re.I) is not None, 'No successful actual Inno compile witness')
    for field, source in [('build_log_sha256', build['build_log']), ('inno_log_sha256', build['inno_log'])]:
        if field in build:
            v.require(str(build[field]).lower() == v.sha(source), f'{field} differs from actual log')
    installer = v.json(proof / 'Installer/Acceptance.json')
    v.flags(installer, ['passed', 'mainInstallationUnchanged', 'separateAppId'], 'Installer')
    v.require(installer.get('observedExitCode') == 0, 'Installer native exit failed')
    v.require(v.samepath(installer['sourcePackage'], package), 'Installer verified a different package')
    installed = Path(installer['installedRoot']).resolve(strict=True)
    v.require(v.samepath(installed, args.installed_root), 'Unexpected installer destination')
    v.require(installer.get('mainIdentityBefore') == installer.get('mainIdentityAfter'), 'Primary installation changed')
    v.require(v.sha(installer['installer']) == str(installer['installerSha256']).lower(), 'Installer executable hash mismatch')
    v.require(v.sha(installed / native_relative) == native_hash, 'Installed native executable differs from release package')
    files = installer.get('files', [])
    v.require(files and len({f['relative'].replace('\\', '/').casefold() for f in files}) == len(files), 'Installer payload census missing/duplicated')
    for f in files:
        relative = Path(f['relative'])
        v.require(not relative.is_absolute() and '..' not in relative.parts, 'Unsafe installer payload path')
        original, actual = package / relative, installed / relative
        expected = str(f['sha256']).lower()
        v.require(v.sha(original) == expected and v.sha(actual) == expected, f'Installed payload differs: {relative}')
        v.require(actual.stat().st_size == f['bytes'], f'Installed payload byte count differs: {relative}')
    v.require(any(v.samepath(package / f['relative'], package / native_relative) for f in files), 'Installer census omits original native executable')
    if installer.get('logSha256'):
        install_log = args.installer_log
        v.require(v.sha(install_log) == str(installer['logSha256']).lower(), 'Installer log hash mismatch')
    results = []
    census = v.json(proof / 'ReservedPaletteSourceCensus.json')
    source_resources = {row['source']: row for row in census['resources']}
    for name, mode in CASES.items():
        folder = proof / name
        invocation = v.json(folder / 'Invocation.json')
        acceptance = v.json(folder / 'Acceptance.json')
        process = v.json(folder / 'ProcessExit.json')
        launch = v.json(invocation['launchRecord'])
        v.require(invocation.get('mode') == mode and acceptance.get('mode') == mode, f'{name}: exact mode mismatch')
        v.flags(acceptance, ['passed'], name)
        v.emptyerror(acceptance, 'failure', name)
        v.require(acceptance.get('configuration') == 'Shipping', f'{name}: not native Shipping')
        for key in ['used_startup_console_commands', 'injected_advancement']:
            v.require(acceptance.get(key) is False, f'{name}: missing/unsafe {key}')
        v.require(process.get('observedExitCode') == 0, f'{name}: native process failed')
        arguments = invocation.get('arguments', [])
        v.require(isinstance(arguments, list) and arguments, f'{name}: no actual invocation arguments')
        v.require(not any('execcmds' in a.lower() for a in arguments), f'{name}: startup console injection')
        v.require(f'-WadShippingRehearsal={mode}' in arguments, f'{name}: no actual native mode argument')
        v.require(str(invocation.get('sha256', '')).lower() == native_hash
                  and str(launch.get('executableSha256', '')).lower() == native_hash, f'{name}: tested executable differs')
        v.require(v.samepath(launch['sourcePackageRoot'], installed)
                  and v.samepath(launch['sourceExecutable'], installed / native_relative), f'{name}: did not launch installed original payload')
        v.require(v.samepath(invocation['sourceExecutable'], launch['executable']), f'{name}: launcher/runtime mismatch')
        v.require(v.sha(launch['sourceExecutable']) == native_hash and v.sha(launch['executable']) == native_hash, f'{name}: current staged/installed executable bytes differ')
        archives = launch.get('archiveFiles', [])
        v.require(archives, f'{name}: no staged archive witnesses')
        for archive in archives:
            p = Path(archive['Path'])
            relative = p.relative_to(Path(launch['runtimePackageRoot']))
            digest = str(archive['Sha256']).lower()
            v.require(v.sha(p) == digest and v.sha(installed / relative) == digest and v.sha(package / relative) == digest, f'{name}: staged/installed/release archive mismatch')
        if mode in ['characterpath', 'characterreload']:
            v.require(acceptance.get('class') == 2 and acceptance.get('level') == 1 and acceptance.get('map') == 'L30', f'{name}: normal Mage identity/level/arrival mismatch')
            v.require(acceptance.get('restored_checkpoint') is (mode == 'characterreload'), f'{name}: restoration flag mismatch')
            suffix = 'mage-restored-active-feather-fall' if mode == 'characterreload' else 'mage-active-feather-fall'
            v.png(folder / f'Review-{suffix}.png')
            if mode == 'characterpath':
                v.require(not any(re.search(r'Wad(?:XP|Items|Load)=', a, re.I) for a in arguments), f'{name}: supplied progression/ownership URL')
        else:
            report = v.json(folder / 'Review.json')
            v.flags(report, ['passed'], name)
            v.emptyerror(report, 'error', name)
            if mode == 'loop13reload':
                expected_class = 4 if 'Priest' in name else 8
                v.require(acceptance.get('class') == expected_class and acceptance.get('level') == 9
                          and acceptance.get('restored_checkpoint') is True and acceptance.get('map') == 'WadTown', f'{name}: earned identity/reload mismatch')
                v.require(report.get('schema') == 3, f'{name}: expected deep comparison schema 3')
                v.flags(report, ['complete', 'final_alias_matches_continuous_witness', 'all_30_worlds_deep_equal',
                                 'normal_result_dismissal_no_extra_reward', 'recorded_town_transactions_validated',
                                 'recorded_retries_validated'], name)
                witness = v.json(folder / 'Loop13-campaign-state.json')
                v.flags(witness, ['passed', 'complete', 'observer_performed_one_checkpoint_witness'], name + ' earned witness')
                v.require(witness.get('schema') == 3, f'{name}: original observer schema missing')
                decoded = base64.b64decode(witness['witness_base64'], validate=True)
                v.require(hashlib.sha1(decoded).hexdigest() == witness['witness_sha1'].lower(), f'{name}: immutable original witness hash mismatch')
                v.require(len(set(witness['maps'])) == 30, f'{name}: original witness lacks all 30 maps')
            elif mode == 'reservedpalette':
                surface = 'Surface' in name
                source_key = report['source'] + '/' + report['entry'] if surface else report['source']
                v.require(source_key in source_resources, f'{name}: source absent from independent census')
                source_row = source_resources[source_key]
                source_size = source_row['mips'][0]['size'] if surface else source_row['size']
                expected_size = tuple(value * 4 for value in source_size)
                v.flags(report, ['complete', 'capture_renderer_cvars_restored_exactly', 'normal_postprocess_actual_shader_ready',
                                 'night_postprocess_actual_shader_ready', 'foreground_actual_shader_ready'], name)
                v.require(report.get('surface') is surface and report.get('reserved_source_texels_measured') == (120 if surface else 52), f'{name}: wrong actual source texel witness')
                for key in ['reserved_zero_full_max_error', 'reserved_private_views_max_error', 'foreground_0_1_units_occlusion_max_error']:
                    v.require(key in report and report[key] == 0, f'{name}: nonzero/missing {key}')
                for suffix in ['full', 'zero-shade', 'private-night', 'foreground-night', 'foreground-control']:
                    v.png(folder / f'Review-{suffix}.png', expected_size)
                if surface:
                    v.flags(report, ['gpu_all_five_authored_lods_exercised', 'gpu_minification_differs_from_same_uv_lod_zero'], name)
                    rows = report.get('gpu_authored_lods', [])
                    v.require(len(rows) == 5 and {r['authored_lod'] for r in rows} == set(range(5)), f'{name}: incomplete authored LOD sweep')
                    for row in rows:
                        v.flags(row, ['passed', 'color_and_mask_max_lod_parameters_equal'], name + ' LOD')
                        error = row.get('uv_offset_alignment_mean_rgb_error')
                        v.require(v.finite(error) and 0 <= error <= 3/255, f'{name}: invalid LOD alignment error')
                        for suffix in ['full', 'zero', 'offset']:
                            v.png(folder / f'Review-authored-lod-{row["authored_lod"]}-{suffix}.png')
            elif mode == 'wandimpacts':
                v.flags(report, ['complete'], name)
                rows = report.get('impacts', [])
                expected = {4002: (82, 9109, 0), 4015: (83, 9113, 0), 4004: (86, 9103, 0),
                            4006: (87, 9109, -20), 4000: (97, 9106, -20), 4003: (98, 9100, -25)}
                v.require(len(rows) == 6 and {r['source_projectile_type'] for r in rows} == set(expected), f'{name}: wrong six impact families')
                for row in rows:
                    kind = row['source_projectile_type']
                    v.require((row.get('source_effect_type'), row.get('source_pcm'), row.get('source_z_offset')) == expected[kind], f'{name}: impact source mapping mismatch')
                    v.flags(row, ['actual_collision', 'animation_and_lifetime_passed'], name + ' impact')
                    v.require(row.get('actual_impact_count') == (4 if kind == 4003 else 1)
                              and row.get('flames_surviving_until_tick_80') == (3 if kind == 4003 else 0), f'{name}: flame count/lifetime mismatch')
                    ticks, frames = row.get('frame_ticks'), row.get('frame_count')
                    v.require(isinstance(ticks, int) and ticks > 0 and isinstance(frames, int) and frames > 1, f'{name}: original frame census missing')
                    v.require(row.get('actual_last_frame') == frames - 1
                              and math.isclose(row.get('explosion_lifetime_seconds', -1), frames*ticks/70, abs_tol=1e-8), f'{name}: final frame/lifetime witness mismatch')
                    for suffix in ['first', 'next']:
                        v.require(row.get(f'{suffix}_colored_pixels', 0) >= 16, f'{name}: no actual GPU signal')
                        image = folder / f'Review-{kind}-{suffix}.png'
                        v.png(image)
                        v.require(Path(row[f'{suffix}_image']).name == image.name, f'{name}: image provenance name mismatch')
            elif mode == 'sourcepicking':
                v.flags(report, ['strict_front_override', 'opaque_raw_original_pixel', 'opaque_picker_front_match',
                    'opaque_front_viewport_click_collected', 'transparent_center_5x5_fallback',
                    'transparent_front_actual_click_collected_rear', 'source199_actual_use_collected',
                    'source200_actual_use_refused', 'real_visible_wall_actual_use_refused', 'nongrab_scenery_actual_click_refused'], name)
                v.require(report.get('requested_front_full_type') == 32968 and report['front'].get('source_type') == 32968
                          and 32968 in report['front'].get('provenance_full_types', []), f'{name}: packed identity missing')
                v.require(report.get('inside_integer_xy_distance') == 199 and report['range200'].get('integer_xy_distance') == 200, f'{name}: source range bounds missing')
                for suffix in ['opaque-front', 'transparent-rear', 'range199', 'range200', 'real-wall', 'nongrab-scenery']:
                    v.png(folder / f'Picking-{suffix}.png')
        results.append({'case': name, 'mode': mode, 'passed': True, 'native_executable_sha256': native_hash})
    # Re-read every evidence input before publishing so a concurrently changed file
    # can never leave a successful acceptance attached to mixed generations.
    for path, info in list(v.inputs.items()):
        digest = hashlib.sha256()
        with Path(path).open('rb') as source:
            for chunk in iter(lambda: source.read(1024*1024), b''):
                digest.update(chunk)
        v.require(digest.hexdigest() == info['sha256'], f'Input changed before publication: {path}')
    output = args.output or proof / 'FinalShipping-Acceptance.json'
    v.require(not output.exists(), 'Immutable final acceptance already exists')
    report = {'schema': 1, 'passed': True, 'complete': True, 'source_commit': COMMIT,
              'package_root': str(package), 'installed_root': str(installed),
              'native_executable_sha256': native_hash, 'cases': results, 'inputs': v.inputs,
              'character_evidence_basis': 'Actual native Shipping class/level/restoration/no-console/no-advancement fields plus captured Feather Fall HUD. Owned spell, identity, attributes and normal UI path assertions execute in native characterpath/characterreload completion code. Shipping logging is disabled; no absent log marker or invented owned-UI JSON flag is claimed.',
              'scope': 'Final separate installer payload and eight isolated native Shipping rehearsals. Old earned Priest/Paladin saves are compatibility reloads with native schema-3 deep 30-world comparison; graphics/picking/impact cases are controlled fixtures, not new campaign completion. No exact indexed renderer or exact shrapnel trajectory claim.'}
    with output.open('x', encoding='utf-8', newline='\n') as target:
        json.dump(report, target, indent=2)
        target.write('\n')
    print(json.dumps({'passed': True, 'output': str(output), 'cases': len(results), 'inputs_hashed': len(v.inputs)}))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--proof', type=Path, default=Path('ReviewArtifacts/TenGoals-20261216'))
    parser.add_argument('--build-record', type=Path, default=Path('ReviewArtifacts/TenGoals-20261216/Installer/BuildRecord.json'))
    parser.add_argument('--package-root', type=Path, default=Path('M:/CodexScratch/UnrealAA/TenGoals-ShippingFinal-20261216/Package-v0.03/Windows'))
    parser.add_argument('--installed-root', type=Path, default=Path('M:/CodexScratch/UnrealAA/TenGoals-Installed-20261216'))
    parser.add_argument('--installer-log', type=Path, default=Path('Saved/Logs/TenGoals-Installer.log'))
    parser.add_argument('--output', type=Path)
    args = parser.parse_args()
    try:
        verify(args)
    except (Rejected, OSError, ValueError, KeyError, TypeError, struct.error) as error:
        print(json.dumps({'passed': False, 'published': False, 'error': str(error)}), file=sys.stderr)
        return 1
    return 0

if __name__ == '__main__':
    raise SystemExit(main())
