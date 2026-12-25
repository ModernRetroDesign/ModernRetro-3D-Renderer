#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Prepare an isolated ordinary Windows runner; never retrieves credentials or installs a service."""
from __future__ import annotations
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import shutil
import stat
import sys
import urllib.request
import zipfile
import ci_native_qualification as q

RUNNER_VERSION = '2.339.1'
RUNNER_SHA256 = 'f9db00513c1fd98332b2a58c3a4ddc9598074e90f729f465c71a3057048ec54d'
RUNNER_BYTES = 74973562
RUNNER_NAME = 'actions-runner-win-x64-' + RUNNER_VERSION + '.zip'
RUNNER_URL = 'https://github.com/actions/runner/releases/download/v' + RUNNER_VERSION + '/' + RUNNER_NAME
OWNER = 'MRR native GPU runner host v1\n' + q.REPOSITORY + '\n'

def checked_host(path, existing=False):
    path = Path(path).absolute()
    q.demand(path.parent != path and not str(path).startswith(('\\\\','//')), 'A local non-root runner directory is required')
    for part in [path, *path.parents]:
        q.demand(not part.is_symlink() and not (part.exists() and getattr(part.lstat(), 'st_file_attributes', 0) & 0x400),
                 'Reparse runner path refused')
    if existing:
        marker = path / '.owner'
        q.demand(marker.is_file() and marker.stat().st_nlink == 1 and marker.read_text() == OWNER,
                 'Unowned runner directory refused')
    else:
        q.demand(not path.exists() and path.parent.is_dir(), 'Fresh runner directory with an existing parent required')
    return path

def command_path(path):
    text = str(path)
    # Delayed expansion is explicitly disabled in generated scripts, so ! is literal.
    q.demand(not any(c in text for c in '%&^<>"\r\n\0'), 'Unsupported command-script path characters')
    return text

def prepare(reference, validation_file, host):
    cache = Path(reference).absolute() / 'CMakeCache.txt'
    q.checked_local_path(str(cache))
    values = {line.split(':',1)[0]: line.split('=',1)[1] for line in cache.read_text(encoding='utf-8').splitlines()
              if ':' in line and '=' in line and not line.startswith(('#','//'))}
    settings = {'format':'mrr-private-native-ci-settings','version':1,
        'sdk':{k:values.get(k,'') for k in sorted(q.SDK_KEYS)},
        'tools':{'cmake':values.get('CMAKE_COMMAND',''),'ninja':values.get('CMAKE_MAKE_PROGRAM',''),
                 'glslang':values.get('MRR_GLSLANG','')},
        'dependencySources':{k:values['FETCHCONTENT_SOURCE_DIR_'+k] for k in sorted(q.SOURCE_KEYS)
                             if values.get('FETCHCONTENT_SOURCE_DIR_'+k)},
        'upgradeBaseline':values.get('MRR_M29_UPGRADE_BASELINE',''),
        'validationEnv':{},'sdkIdentities':[]}
    private = json.loads(Path(validation_file).read_text(encoding='utf-8'))
    settings['validationEnv'] = {k:v for k,v in private.items() if k in q.VALIDATION_KEYS}
    q.demand(settings['validationEnv'].get('VK_INSTANCE_LAYERS') == 'VK_LAYER_KHRONOS_validation'
             and settings['validationEnv'].get('VK_LAYER_VALIDATE_SYNC') == '1', 'Qualified Vulkan validation configuration required')
    identities = [Path(settings['sdk']['MRR_ARES_SDK']) / name for name in
                  ['mrr_ares_native.dll','mrr-state-interface.txt','mrr-progress-interface.txt']]
    identities += [Path(settings['sdk']['MRR_SAMEBOY_ROOT']) / 'build/lib/libsameboy.dll']
    ffmpeg = q.checked_local_path(settings['sdk']['MRR_FFMPEG_ROOT'])
    identities += sorted(ffmpeg.rglob('*.dll'))
    q.demand(len(identities) >= 9, 'Pinned native/decoder DLL inputs unavailable')
    for path in identities:
        q.checked_local_path(str(path))
        settings['sdkIdentities'].append({'path':str(path),'sha256':q.digest(path)})
    for value in [*settings['sdk'].values(), *settings['tools'].values(),
                  *settings['dependencySources'].values(), settings['upgradeBaseline']]:
        q.checked_local_path(value)
    host = checked_host(host)
    runner = host / 'r'
    config = host / 'native-qualification.private.json'
    python_dir = command_path(Path(sys.executable).parent)
    git = shutil.which('git')
    installed_git = Path(os.environ.get('ProgramFiles', 'C:/Program Files')) / 'Git/cmd/git.exe'
    if installed_git.is_file():
        git = str(installed_git)
    q.demand(git is not None and 'openai.codex' not in git.casefold(), 'Ordinary installed Git is required')
    # A deterministic ordinary desktop tool PATH, not the agent execution environment.
    system = Path(os.environ.get('SystemRoot','C:/Windows'))
    path = ';'.join([python_dir, command_path(Path(git).parent),
                    command_path(Path(settings['tools']['cmake']).parent),
                    command_path(Path(settings['tools']['ninja']).parent),
                    str(system/'System32'), str(system), str(system/'System32/Wbem'),
                    str(system/'System32/WindowsPowerShell/v1.0')])
    command_path(config)
    command_path(runner)
    host.mkdir()
    (host / '.owner').write_text(OWNER, encoding='utf-8', newline='\n')
    q.write(config, settings)
    q.load_settings(config)  # Verify actual identity/schema before creating any launcher.
    common = '@echo off\r\nsetlocal DisableDelayedExpansion\r\nset "PATH=' + path + '"\r\n'
    register = common + 'cd /d "' + str(runner) + '"\r\n' + (
        'echo Register only with the intended repository using its one-time registration token.\r\n'
        'echo When asked about a Windows service, choose N. Never paste a token into chat.\r\n'
        'call config.cmd --url https://github.com/' + q.REPOSITORY +
        ' --name mrr-native-gpu --labels mrr-native,mrr-gpu --work w\r\n'
        'exit /b %errorlevel%\r\n')
    start = common + 'set "MRR_NATIVE_QUALIFICATION_CONFIG=' + str(config) + '"\r\n' + (
        'cd /d "' + str(runner) + '"\r\n'
        'if not exist .runner (echo Register the runner first. & exit /b 2)\r\n'
        'echo Dedicated native/GPU runner: keep the graphical session available during qualification.\r\n'
        'call run.cmd\r\nexit /b %errorlevel%\r\n')
    for name, text in [('RegisterRunner.cmd',register),('StartRunner.cmd',start)]:
        with (host/name).open('x',encoding='utf-8',newline='') as output:
            output.write(text)
    q.write(host/'preparation.private.json', {'repository':q.REPOSITORY,'runnerVersion':RUNNER_VERSION,
        'runnerArchiveSha256':RUNNER_SHA256,'sdkInputsCaptured':len(identities),
        'registrationPerformed':False,'serviceInstalled':False,'securitySettingsChanged':False,
        'credentialsRead':False,'runnerLabels':['self-hosted','Windows','X64','mrr-native','mrr-gpu']})
    print('Private pinned-SDK configuration and ordinary registration/start launchers prepared. No credentials read; no runner registered.')

def download(host):
    host = checked_host(host, existing=True)
    q.load_settings(host/'native-qualification.private.json')
    archive = host / RUNNER_NAME
    runner = host / 'r'
    q.demand(not archive.exists() and not runner.exists(), 'Existing download/runner preserved; no overwrite permitted')
    sha = hashlib.sha256()
    size = 0
    with urllib.request.urlopen(urllib.request.Request(RUNNER_URL, headers={'User-Agent':'ModernRetro3dRenderer-native-runner-setup'}), timeout=60) as response, archive.open('xb') as output:
        while block := response.read(1024*1024):
            size += len(block)
            q.demand(size <= RUNNER_BYTES, 'Official archive size bound exceeded')
            sha.update(block)
            output.write(block)
    q.demand(size == RUNNER_BYTES and sha.hexdigest() == RUNNER_SHA256, 'Official runner archive identity mismatch; not extracted or executed')
    with zipfile.ZipFile(archive) as package:
        names = set()
        items = package.infolist()
        q.demand(len(items) <= 50000 and sum(x.file_size for x in items) <= 1024**3, 'Runner extraction bounds exceeded')
        for item in items:
            name = item.filename.replace('\\','/')
            path = PurePosixPath(name)
            q.demand(not path.is_absolute() and '..' not in path.parts and ':' not in name and
                     name.casefold() not in names and not stat.S_ISLNK(item.external_attr >> 16), 'Unsafe runner archive entry')
            names.add(name.casefold())
        runner.mkdir()
        package.extractall(runner)
    q.demand((runner/'config.cmd').is_file() and (runner/'run.cmd').is_file() and
             (runner/'bin/Runner.Listener.exe').is_file(), 'Official runner payload incomplete')
    q.write(host/'download-verification.private.json', {'url':RUNNER_URL,'sha256':sha.hexdigest(),
        'bytes':size,'files':len(items),'registrationPerformed':False,'serviceInstalled':False,
        'executed':False,'previousDataChanged':False})
    print('Official Windows x64 runner archive verified and extracted. Registration has not been performed.')

def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest='action', required=True)
    setup = sub.add_parser('prepare')
    setup.add_argument('--reference-build', type=Path, required=True)
    setup.add_argument('--validation-env-file', type=Path, required=True)
    setup.add_argument('--host-root', type=Path, required=True)
    install = sub.add_parser('download')
    install.add_argument('--host-root', type=Path, required=True)
    args = parser.parse_args(argv)
    if args.action == 'prepare':
        prepare(args.reference_build, args.validation_env_file, args.host_root)
    else:
        download(args.host_root)

if __name__ == '__main__':
    try:
        main()
    except (ValueError, OSError, json.JSONDecodeError) as error:
        detail = str(error) if isinstance(error, ValueError) else type(error).__name__
        print('Native runner setup refused/incomplete: ' + detail, file=sys.stderr)
        raise SystemExit(2)
