#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Trusted native/GPU CI driver. Existing CTest commands and limits remain authoritative."""
from __future__ import annotations
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
REPOSITORY = 'ModernRetroDesign/ModernRetro-3D-Renderer'
ACTOR = 'ModernRetroDesign'
REFS = {'refs/heads/main', 'refs/heads/codex/m29-qualification-followup'}
PROHIBITED = {'disc_native_observation': 'NOT_RUN_PROHIBITED: existing M27.5 instruction'}
SDK_KEYS = {'MRR_ARES_SDK', 'MRR_ARES_LLVM_DIR', 'MRR_SAMEBOY_ROOT',
            'MRR_SAMEBOY_LLVM_DIR', 'MRR_RGBDS_DIR', 'MRR_N64_ZIG',
            'MRR_FFMPEG_ROOT', 'MRR_ARCHIVE_DIR'}
SOURCE_KEYS = {'DOCTEST', 'IMGUI', 'JSON', 'SDL3', 'VOLK', 'VULKANHEADERS'}
VALIDATION_KEYS = {'VK_INSTANCE_LAYERS', 'VK_LAYER_VALIDATE_SYNC',
                   'VK_LOADER_LAYERS_DISABLE', 'VK_LOADER_LAYERS_ENABLE', 'VK_LAYER_PATH'}
REQUIRED_TESTS = {'emulator_scope', 'file_publication', 'remaster_project',
    'private_save_storage', 'ui_experience', 'ui_navigation', 'renderer_m29_interface',
    'renderer_m29_native_input', 'renderer_direct_opening', 'renderer_m29_upgrade',
    'recording_m29_duration30', 'recording_m29_duration60', 'recording_m29_maxsize',
    'ps1_native', 'n64_native', 'gameboy_progress_process', 'vulkan_project_native',
    'vulkan_smoke', 'remaster_project_performance'}

def demand(condition, message):
    if not condition:
        raise ValueError(message)

def digest(path):
    h = hashlib.sha256()
    with Path(path).open('rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            h.update(block)
    return h.hexdigest()

def write(path, value):
    with Path(path).open('x', encoding='utf-8', newline='\n') as stream:
        json.dump(value, stream, indent=2)
        stream.write('\n')

def checked_local_path(value):
    demand(isinstance(value, str) and value and not any(c in value for c in '\r\n\0'), 'Invalid local input path')
    demand(not value.startswith(('\\\\', '//')) and '://' not in value, 'Remote input refused')
    path = Path(value)
    demand(path.is_absolute() and path.exists() and not path.is_symlink(), 'Required absolute local input unavailable')
    demand(not getattr(path.lstat(), 'st_file_attributes', 0) & 0x400, 'Reparse input refused')
    if path.is_file():
        demand(path.stat().st_nlink == 1, 'Aliased input refused')
    return path

def load_settings(path):
    path = checked_local_path(str(path))
    demand(path.is_file() and path.stat().st_size <= 65536, 'Settings size bound')
    settings = json.loads(path.read_text(encoding='utf-8'))
    demand(isinstance(settings, dict) and set(settings) == {
        'format', 'version', 'sdk', 'tools', 'dependencySources', 'upgradeBaseline',
        'validationEnv', 'sdkIdentities'}, 'Unknown or missing native settings fields')
    demand(settings['format'] == 'mrr-private-native-ci-settings' and settings['version'] == 1, 'Unsupported native settings')
    demand(isinstance(settings['sdk'], dict) and set(settings['sdk']) == SDK_KEYS, 'All pinned SDK inputs required; no core-only fallback')
    demand(isinstance(settings['tools'], dict) and set(settings['tools']) == {'cmake', 'ninja', 'glslang'}, 'Pinned tool inputs required')
    demand(isinstance(settings['dependencySources'], dict) and set(settings['dependencySources']) <= SOURCE_KEYS, 'Unknown dependency override')
    for value in [*settings['sdk'].values(), *settings['tools'].values(),
                  *settings['dependencySources'].values(), settings['upgradeBaseline']]:
        checked_local_path(value)
    validation = settings['validationEnv']
    demand(isinstance(validation, dict) and set(validation) <= VALIDATION_KEYS
           and all(isinstance(v, str) and '\0' not in v and '\n' not in v for v in validation.values()), 'Unknown validation environment input')
    demand(validation.get('VK_INSTANCE_LAYERS') == 'VK_LAYER_KHRONOS_validation'
           and validation.get('VK_LAYER_VALIDATE_SYNC') == '1', 'Actual synchronization validation required')
    if 'VK_LAYER_PATH' in validation:
        checked_local_path(validation['VK_LAYER_PATH'])
    demand(isinstance(settings['sdkIdentities'], list) and len(settings['sdkIdentities']) >= 2, 'SDK identities required')
    identities = set()
    for item in settings['sdkIdentities']:
        demand(isinstance(item, dict) and set(item) == {'path', 'sha256'}
               and isinstance(item['sha256'], str) and re.fullmatch('[0-9a-f]{64}', item['sha256']), 'Invalid SDK identity')
        source = checked_local_path(item['path'])
        demand(source.is_file() and digest(source) == item['sha256'], 'Pinned SDK identity changed')
        identities.add(source.resolve())
    demand((Path(settings['sdk']['MRR_ARES_SDK']) / 'mrr_ares_native.dll').resolve() in identities,
           'ares binary identity missing')
    demand((Path(settings['sdk']['MRR_SAMEBOY_ROOT']) / 'build/lib/libsameboy.dll').resolve() in identities,
           'SameBoy binary identity missing')
    return settings

def authorize(env, head):
    demand(env.get('GITHUB_ACTIONS') == 'true' and env.get('GITHUB_REPOSITORY') == REPOSITORY,
           'Execution requires the intended GitHub Actions repository')
    demand(env.get('GITHUB_ACTOR') == ACTOR and env.get('GITHUB_EVENT_NAME') == 'workflow_dispatch',
           'Only owner-triggered manual qualification is allowed')
    demand(env.get('GITHUB_REF') in REFS, 'Unreviewed qualification ref refused')
    expected = env.get('MRR_EXPECTED_SOURCE_SHA', '')
    demand(re.fullmatch('[0-9a-f]{40}', expected) and expected == head == env.get('GITHUB_SHA'),
           'Expected source SHA must exactly match the workflow and checkout')
    demand(env.get('SESSIONNAME', '').casefold() != 'services', 'Interactive graphical session required')

def catalog_scope(catalog):
    names = [t['name'] for t in catalog['tests']]
    demand(len(names) == len(set(names)), 'Duplicate CTest registration')
    missing = REQUIRED_TESTS - set(names)
    demand(not missing, 'Incomplete native/GPU catalog: ' + ', '.join(sorted(missing)))
    blocked = {n: PROHIBITED[n] for n in names if n in PROHIBITED}
    allowed = [n for n in names if n not in blocked]
    return names, allowed, blocked

def verify_plan(plan, discovered, allowed):
    demand(not set(plan['selected']) & set(PROHIBITED), 'Wrapper plan would execute a prohibited diagnostic')
    demand(set(plan['selected']) == set(allowed), 'Wrapper plan changed the required permitted selection')
    demand(set(allowed) <= set(discovered), 'Plan contains undiscovered tests')

def gate_result(result, names, blocked):
    return (not blocked and result.get('passed') is True and result.get('inputsStable') is True
            and result.get('scope') == 'FULL_CONFIGURED_SUITE'
            and set(result.get('selected', [])) == set(names))

def clean_environment(source):
    # No GitHub tokens, registration credentials, user game/BIOS paths or arbitrary env entries.
    allowed = {'PATH', 'PATHEXT', 'SYSTEMROOT', 'WINDIR', 'SYSTEMDRIVE', 'COMSPEC',
               'TEMP', 'TMP', 'USERPROFILE', 'APPDATA', 'LOCALAPPDATA', 'PROGRAMDATA',
               'PROGRAMFILES', 'PROGRAMFILES(X86)', 'COMMONPROGRAMFILES', 'COMMONPROGRAMFILES(X86)',
               'NUMBER_OF_PROCESSORS', 'PROCESSOR_ARCHITECTURE', 'OS', 'HOMEDRIVE', 'HOMEPATH'}
    return {k.upper(): v for k, v in source.items() if k.upper() in allowed}

def developer_environment(env):
    vswhere = Path(env.get('PROGRAMFILES(X86)', 'C:/Program Files (x86)')) / 'Microsoft Visual Studio/Installer/vswhere.exe'
    demand(vswhere.is_file(), 'Visual Studio Installer vswhere required')
    found = subprocess.check_output([str(vswhere), '-latest', '-products', '*', '-version', '[17.0,18.0)',
        '-requires', 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64', '-property', 'installationPath'], env=env, text=True).strip()
    demand(found and not any(c in found for c in '"%!\r\n'), 'Supported Visual Studio2022 tools unavailable')
    command = Path(found) / 'Common7/Tools/VsDevCmd.bat'
    demand(command.is_file(), 'Visual Studio developer environment unavailable')
    # cmd.exe uses its own quoting grammar, not the CRT argv quoting produced
    # by list2cmdline. Only the validated installer-owned path enters this code.
    shell_path = Path(env.get('SYSTEMROOT', 'C:/Windows')) / 'System32/cmd.exe'
    # Windows servicing legitimately hardlinks system executables. This fixed
    # OS command interpreter is not a project/SDK data file; those retain the
    # strict alias checks above and in the existing project regression tests.
    demand(shell_path.is_file() and not shell_path.is_symlink()
           and not getattr(shell_path.lstat(), 'st_file_attributes', 0) & 0x400, 'Ordinary Windows command interpreter required')
    shell = str(shell_path)
    line = '"' + shell + '" /d /s /c ""' + str(command) + '" -arch=x64 -host_arch=x64 >nul && set"'
    output = subprocess.check_output(line, executable=shell, env=env, text=True)
    return dict(line.split('=', 1) for line in output.splitlines() if '=' in line and not line.startswith('='))

def run_logged(command, path, env, cwd=ROOT):
    with path.open('x', encoding='utf-8') as log:
        return subprocess.run(command, cwd=cwd, env=env, stdout=log, stderr=subprocess.STDOUT).returncode

def evidence_from_log(path):
    match = re.search(r'^Evidence: (.+)$', path.read_text(encoding='utf-8'), re.MULTILINE)
    demand(match is not None, 'Wrapper did not identify preserved evidence')
    result = Path(match.group(1).strip()).resolve()
    demand(result.is_relative_to((ROOT / 'test-results/regression-workflow').resolve()), 'Unexpected wrapper evidence path')
    return result

def source_identity():
    names = subprocess.check_output(['git', 'ls-files', '-z'], cwd=ROOT).decode().split('\0')[:-1]
    return {n: digest(ROOT / n) for n in names}

def execute(settings, env, output):
    # Import the unchanged regression coordinator; never replace its scheduler/executor.
    spec = importlib.util.spec_from_file_location('mrr_regression', ROOT / 'tools/regression.py')
    wrapper = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(wrapper)
    env = developer_environment(clean_environment(env))
    env.update(settings['validationEnv'])
    build = output / 'build'
    environment = output / 'test-environment.private.json'
    write(environment, env)
    before = source_identity()
    write(output / 'source-identities.private.json', before)
    summary = {'format': 'mrr-private-native-qualification', 'version': 1,
               'sourceSha': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT).decode().strip(),
               'configurations': {}, 'nativeGatePassed': False, 'releasePublished': False}
    cmake = settings['tools']['cmake']
    command = [cmake, '-S', str(ROOT), '-B', str(build), '-G', 'Ninja Multi-Config',
        '-DCMAKE_MAKE_PROGRAM=' + settings['tools']['ninja'], '-DPython3_EXECUTABLE=' + sys.executable,
        '-DMRR_GLSLANG=' + settings['tools']['glslang'], '-DMRR_BUILD_APP=ON', '-DBUILD_TESTING=ON',
        '-DMRR_ENABLE_GPU_TEST=ON', '-DMRR_ENABLE_M29_RECORDING_STRESS=ON',
        '-DMRR_M29_UPGRADE_BASELINE=' + settings['upgradeBaseline']]
    command += ['-D' + k + '=' + v for k, v in sorted(settings['sdk'].items())]
    command += ['-DFETCHCONTENT_SOURCE_DIR_' + k + '=' + v for k, v in sorted(settings['dependencySources'].items())]
    try:
        with wrapper.repository_lock(ROOT):
            demand(run_logged(command, output / 'configure.private.log', env) == 0, 'Native configure failed; private log preserved')
        # Same genuine Debug options as the working ordinary and hosted environments.
        probe = output / 'debug-probe'
        probe.mkdir()
        (probe / 'probe.cpp').write_text('int main() { return 0; }\n', encoding='ascii')
        demand(run_logged(['cl.exe', '/nologo', '/EHsc', '/std:c++20', '/MDd', '/Zi', '/FS',
                          'probe.cpp', '/Fe:probe.exe', '/Fo:probe.obj', '/Fd:compiler.pdb'],
                         output / 'debug-probe.private.log', env, probe) == 0, 'Genuine Debug/PDB probe failed')
        demand((probe / 'compiler.pdb').is_file() and (probe / 'probe.pdb').is_file(), 'Debug PDB missing')
        demand(run_logged([str(probe / 'probe.exe')], output / 'debug-probe-run.private.log', env, probe) == 0,
               'Debug probe execution failed')
        ctest = str(Path(cmake).with_name('ctest.exe'))
        for configuration in ('Release', 'Debug'):
            record = {'status': 'FAIL_OR_INCOMPLETE', 'fullGatePassed': False}
            summary['configurations'][configuration] = record
            try:
                with wrapper.repository_lock(ROOT):
                    code = run_logged([cmake, '--build', str(build), '--config', configuration, '--parallel', '2'],
                                      output / (configuration + '-build.private.log'), env)
                record['buildExitCode'] = code
                demand(code == 0, configuration + ' build failed; private log preserved')
                catalog = json.loads(subprocess.check_output([ctest, '--test-dir', str(build), '-C', configuration,
                                     '--show-only=json-v1'], env=env, cwd=ROOT, text=True))
                write(output / (configuration + '-catalog.private.json'), catalog)
                names, allowed, blocked = catalog_scope(catalog)
                record.update(discovered=len(names), permitted=len(allowed), blocked=blocked)
                args = [sys.executable, str(ROOT / 'tools/regression.py'), '--build-dir', str(build),
                        '--config', configuration, '--jobs', '1', '--env-file', str(environment),
                        '--reason', 'Native/GPU qualification of exact reviewed source, all permitted registered cases; original assertions/timeouts and coordinator retained. Prohibited M27.5 diagnostic remains blocked, never counted as passed.']
                args += ['--level', 'quick', '--tests', *allowed] if blocked else ['--level', 'full']
                plan_log = output / (configuration + '-plan.private.log')
                demand(run_logged(args, plan_log, env) == 0, 'Qualification plan failed')
                plan = json.loads((evidence_from_log(plan_log) / 'plan.json').read_text())
                verify_plan(plan, names, allowed)
                # No source changes between reviewed plan and execution are accepted.
                demand(source_identity() == before, 'Source changed before test execution')
                run_log = output / (configuration + '-tests.private.log')
                code = run_logged(args + ['--run'], run_log, env)
                evidence = evidence_from_log(run_log)
                record['evidence'] = str(evidence)
                result = json.loads((evidence / 'result.json').read_text())
                record.update(testExitCode=code, permittedTestsPassed=result.get('passed') is True,
                              fullGatePassed=gate_result(result, names, blocked),
                              status='PASS' if gate_result(result, names, blocked) else 'FAIL_OR_INCOMPLETE')
            except (ValueError, OSError, subprocess.SubprocessError) as error:
                record['error'] = str(error)
            print(configuration + ': ' + record['status'] + '; fullGatePassed=' + str(record['fullGatePassed']), flush=True)
        summary['sourceInputsUnchanged'] = source_identity() == before
        summary['nativeGatePassed'] = summary['sourceInputsUnchanged'] and all(
            summary['configurations'][c]['fullGatePassed'] for c in ('Release', 'Debug'))
        summary['sdkInputsUnchanged'] = all(digest(v['path']) == v['sha256'] for v in settings['sdkIdentities'])
        summary['nativeGatePassed'] &= summary['sdkInputsUnchanged']
    except (ValueError, OSError, subprocess.SubprocessError) as error:
        summary['error'] = str(error)
    finally:
        write(output / 'qualification.private.json', summary)
    return 0 if summary['nativeGatePassed'] else 1

def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--plan', action='store_true', help='Validate inputs and print scope; no compiler/tests/registration')
    parser.add_argument('--config-file', type=Path, default=os.environ.get('MRR_NATIVE_QUALIFICATION_CONFIG'))
    args = parser.parse_args(argv)
    demand(args.config_file is not None, 'Private native runner configuration required')
    settings = load_settings(args.config_file)
    if args.plan:
        print(json.dumps({'configurations': ['Release', 'Debug'], 'nativeGpu': True,
                          'pinnedInputsValidated': True, 'prohibitedTests': PROHIBITED,
                          'blockedDiagnosticPreventsFullPass': True, 'compilerFlagsChanged': False,
                          'runnerRegistered': False, 'executed': False}, indent=2))
        return 0
    head = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT).decode().strip()
    authorize(os.environ, head)
    demand(os.name == 'nt', 'Windows native runner required')
    import ctypes
    session = ctypes.c_ulong()
    demand(ctypes.windll.kernel32.ProcessIdToSessionId(os.getpid(), ctypes.byref(session)) and session.value != 0,
           'A logged-in graphical session is required; no Session0 workaround is permitted')
    demand(not subprocess.check_output(['git', 'status', '--porcelain'], cwd=ROOT).strip(), 'Clean exact-source checkout required')
    relative = os.environ.get('MRR_QUALIFICATION_OUTPUT', '')
    demand(relative and not Path(relative).is_absolute(), 'CI-relative fresh output required')
    output = (ROOT / relative).resolve()
    demand(output.is_relative_to((ROOT / 'out').resolve()) and not output.exists(), 'Fresh isolated output below checkout/out required')
    at = ROOT
    for part in output.relative_to(ROOT).parts:
        at /= part
        demand(not at.is_symlink() and not (at.exists() and getattr(at.lstat(), 'st_file_attributes', 0) & 0x400), 'Reparse output refused')
    output.mkdir(parents=True)
    return execute(settings, dict(os.environ), output)

if __name__ == '__main__':
    try:
        raise SystemExit(main())
    except (ValueError, OSError, subprocess.SubprocessError, json.JSONDecodeError) as error:
        # Avoid echoing paths, env, credentials, or private child output to public job logs.
        detail = str(error) if isinstance(error, ValueError) else type(error).__name__
        print('Native qualification refused/incomplete: ' + detail, file=sys.stderr)
        raise SystemExit(2)
