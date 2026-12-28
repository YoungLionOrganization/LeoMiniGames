# SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
"""Control-flow regressions using fake tools; these do not test Android devices."""
import json
import importlib.util
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import textwrap
import unittest

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('android_logcat', ROOT/'tools/ci/validate_android_logcat.py')
android_logcat = importlib.util.module_from_spec(spec)
spec.loader.exec_module(android_logcat)
spec = importlib.util.spec_from_file_location('audio_capture', ROOT/'tools/ci/validate_audio_capture.py')
audio_capture = importlib.util.module_from_spec(spec)
spec.loader.exec_module(audio_capture)


class UbuntuQtHostTests(unittest.TestCase):
    def test_scoped_install_precedes_qt_and_keeps_jammy_defaults(self):
        command = 'bash tools/ci/install_qt_host_deps.sh'
        ci = (ROOT/'.github/workflows/ci.yml').read_text()
        self.assertEqual(ci.count(command), 2)
        linux, android = ci.split(command)[1:]
        self.assertIn("if: startsWith(matrix.runner, 'ubuntu-24.04')", ci.split(command)[0])
        self.assertIn("install-deps: ${{ matrix.runner == 'ubuntu-22.04' }}", linux)
        self.assertIn('install-deps: false', android)
        qt_next = (ROOT/'.github/workflows/qt-next.yml').read_text()
        before, after = qt_next.split(command)
        self.assertIn("if: runner.os == 'Linux'", before)
        self.assertIn('install-deps: false', after)

    def test_ubuntu_only_qt_packages_and_failures(self):
        with tempfile.TemporaryDirectory() as tmp:
            fake = Path(tmp)/'sudo'
            fake.write_text('#!/bin/bash\necho "$@"\n'
                            'if [[ "${!#}" == update ]]; then exit "$UPDATE_RC"; fi\n'
                            'exit "$INSTALL_RC"\n')
            fake.chmod(0o755)
            for update, install in ((100, 0), (0, 100), (0, 0)):
                run = subprocess.run(['bash', ROOT/'tools/ci/install_qt_host_deps.sh'],
                                     env=dict(os.environ, PATH=tmp+':'+os.environ['PATH'],
                                              UPDATE_RC=str(update), INSTALL_RC=str(install)),
                                     capture_output=True, text=True)
                self.assertEqual(run.returncode, update or install, run.stderr)
                lines = run.stdout.splitlines()
                self.assertEqual(len(lines), 1 if update else 2)
                for line in lines:
                    self.assertIn('Dir::Etc::sourcelist=/etc/apt/sources.list.d/ubuntu.sources', line)
                    self.assertIn('Dir::Etc::sourceparts=-', line)
                self.assertTrue(lines[0].endswith(' update'))
                if not update:
                    packages = lines[1].split(' install -y ')[1].split()
                    self.assertEqual(len(set(packages)), 22)
                    self.assertTrue({'libxcb-cursor0', 'libpulse-dev', 'libgl1-mesa-dev'} <= set(packages))


class AndroidOpenSslHostTests(unittest.TestCase):
    def test_all_android_builds_use_scoped_apt(self):
        for workflow in ('ci.yml', 'build-artifacts.yml'):
            source = (ROOT/'.github/workflows'/workflow).read_text()
            self.assertEqual(source.count('bash tools/ci/install_android_openssl_deps.sh'), 2)
            self.assertNotIn('apt-get install -y patchelf perl make', source)

    def test_only_ubuntu_sources_and_update_failure_stops_install(self):
        with tempfile.TemporaryDirectory() as tmp:
            fake = Path(tmp)/'sudo'
            fake.write_text('#!/bin/bash\necho "$@"\n'
                            'if [[ "${!#}" == update ]]; then exit "$UPDATE_RC"; fi\n')
            fake.chmod(0o755)
            for code in (0, 100):
                run = subprocess.run(['bash', ROOT/'tools/ci/install_android_openssl_deps.sh'],
                                     env=dict(os.environ, PATH=tmp+':'+os.environ['PATH'], UPDATE_RC=str(code)),
                                     capture_output=True, text=True)
                self.assertEqual(run.returncode, code, run.stderr)
                lines = run.stdout.splitlines()
                self.assertEqual(len(lines), 1 if code else 2)
                for line in lines:
                    self.assertIn('Dir::Etc::sourcelist=/etc/apt/sources.list.d/ubuntu.sources', line)
                    self.assertIn('Dir::Etc::sourceparts=-', line)
                self.assertTrue(lines[0].endswith(' update'))
                if not code:
                    self.assertTrue(lines[1].endswith('install -y patchelf perl make'))


class AudioCaptureTests(unittest.TestCase):
    def test_real_pcm_accepts_both_wave_polarities(self):
        self.assertEqual(audio_capture.validate(b'\x00\x20\x00\xe0'*100)['audible'], 200)

    def test_silence_and_single_spike_cannot_pass(self):
        for data in (b'\0\0'*1000, b'\xff\x7f'+b'\0\0'*1000):
            with self.assertRaisesRegex(ValueError, 'silent or incomplete'):
                audio_capture.validate(data)

    def test_empty_or_truncated_pcm_cannot_pass(self):
        for data in (b'', b'\0'):
            with self.assertRaises(ValueError):
                audio_capture.validate(data)


class AndroidLogcatTests(unittest.TestCase):
    def test_system_library_failure_is_not_application_crash(self):
        text = '10-02 22:34:13.872 1538 1758 D nativeloader: dlopen failed: library libgeller.so not found'
        self.assertEqual(android_logcat.application_crashes(text, ['2495']), [])

    def test_java_and_native_application_crashes_fail(self):
        for error in ('FATAL EXCEPTION: main', 'Fatal signal 11', 'UnsatisfiedLinkError', 'dlopen failed', 'CANNOT LINK EXECUTABLE'):
            text = f'10-02 22:34:13.872 2495 2495 E AndroidRuntime: {error}'
            self.assertTrue(android_logcat.application_crashes(text, ['2495']))

    def test_crash_before_process_restart_still_fails(self):
        text = '''10-02 22:34:10.015 557 591 I ActivityManager: Start proc 2495:xyz.younglion.leominigames/u0a209
10-02 22:34:13.872 2495 2495 E AndroidRuntime: FATAL EXCEPTION: main
10-02 22:34:14.015 557 591 I ActivityManager: Start proc 3000:xyz.younglion.leominigames/u0a209'''
        self.assertTrue(android_logcat.application_crashes(text, ['3000']))

    def test_native_tombstone_identifies_the_application(self):
        text = '10-02 22:34:13.872 100 100 F DEBUG: pid: 2495, tid: 2496, name: QtThread >>> xyz.younglion.leominigames <<<'
        self.assertTrue(android_logcat.application_crashes(text, ['3000']))


@unittest.skipUnless(sys.platform == 'linux', 'Exercises Linux process environment limits')
class ReleasePublisherTests(unittest.TestCase):
    def run_release_plan(self, releases):
        workflow = (ROOT/'.github/workflows/publish-release.yml').read_text(encoding='utf-8')
        step = workflow.split('      - name: Prepare draft and upload exact asset set\n', 1)[1]
        script = textwrap.dedent(step.split('        run: |\n', 1)[1].split('\n      - name:', 1)[0])
        # Run the actual preparation/plan shell, stopping before any mutation.
        script = script.split('while IFS= read -r stale_id;', 1)[0] + '\nprintf "%s" "$plan"\n'
        with tempfile.TemporaryDirectory() as folder:
            tmp = Path(folder)
            (tmp/'bin').mkdir()
            gh = tmp/'bin/gh'
            gh.write_text('''#!/usr/bin/env python3
import os, sys
from pathlib import Path
if sys.argv[1:] != ['api', 'repos/fixture/repo/releases?per_page=100']:
    raise SystemExit('Unexpected API mutation or request')
sys.stdout.buffer.write(Path(os.environ['RELEASE_FIXTURE']).read_bytes())
''', encoding='utf-8')
            gh.chmod(0o755)
            fixture = tmp/'releases.json'
            fixture.write_text(json.dumps(releases), encoding='utf-8')
            (tmp/'notes.md').write_text('Release notes', encoding='utf-8')
            (tmp/'_validation-summary.md').write_text('## Validation and device-test limits\nUntested hardware.', encoding='utf-8')
            (tmp/'_release-manifest.json').write_text(json.dumps({'source_sha': 'a'*40, 'assets': {}}), encoding='utf-8')
            env = dict(os.environ, PATH=str(tmp/'bin')+os.pathsep+os.environ['PATH'],
                       RELEASE_FIXTURE=str(fixture), GITHUB_REPOSITORY='fixture/repo',
                       NOTES='notes.md', TARGET_SHA='a'*40, TAG='v0.7.3')
            return subprocess.run(['bash', '-e', '-o', 'pipefail'], input=script, cwd=tmp,
                                  env=env, text=True, capture_output=True, timeout=15)

    def test_large_release_collection_recovers_exact_draft(self):
        # Existing repository responses exceed Linux's 128 KiB per-variable limit.
        releases = [{'id': 1, 'tag_name': 'v0.7.2', 'draft': False, 'body': 'x'*300000},
                    {'id': 2, 'tag_name': 'v0.7.3', 'draft': True, 'target_commitish': 'b'*40},
                    {'id': 3, 'tag_name': 'v0.7.3', 'draft': True, 'target_commitish': 'a'*40}]
        result = self.run_release_plan(releases)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(json.loads(result.stdout), {'keep': 3, 'delete': [2]})

    def test_large_collection_still_rejects_public_release(self):
        result = self.run_release_plan([{'id': 1, 'tag_name': 'v0.7.3', 'draft': False, 'body': 'x'*300000}])
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('a non-draft release with this tag already exists', result.stderr)


@unittest.skipUnless(sys.platform == 'linux', 'Exercises Bash build retry control flow')
class AndroidBuildRetryTests(unittest.TestCase):
    def run_build(self, responses, retries=None):
        with tempfile.TemporaryDirectory() as folder:
            tmp = Path(folder)
            bin_dir = tmp/'bin'
            bin_dir.mkdir()
            build = tmp/'build'
            build.mkdir()
            (tmp/'responses.json').write_text(json.dumps(responses))
            for name, body in {
                'cmake': '''#!/usr/bin/env python3
import json, os
from pathlib import Path
root = Path(os.environ['RETRY_FIXTURE'])
count = root/'calls'
index = int(count.read_text()) if count.exists() else 0
count.write_text(str(index+1))
responses = json.loads((root/'responses.json').read_text())
code, message = responses[min(index, len(responses)-1)]
print(message)
raise SystemExit(code)
''',
                'sleep': '''#!/usr/bin/env bash
printf '%s\\n' "$1" >> "$RETRY_FIXTURE/delays"
''',
            }.items():
                path = bin_dir/name
                path.write_text(body)
                path.chmod(0o755)
            env = dict(os.environ, PATH=str(bin_dir)+os.pathsep+os.environ['PATH'],
                       RETRY_FIXTURE=str(tmp), RUNNER_TEMP=str(tmp))
            env.pop('LMG_ANDROID_BUILD_RETRIES', None)
            if retries is not None:
                env['LMG_ANDROID_BUILD_RETRIES'] = str(retries)
            result = subprocess.run(['bash', str(ROOT/'tools/ci/android_build_with_retry.sh'),
                                     str(build), 'apk'], env=env, text=True,
                                    capture_output=True, timeout=15)
            delays = [int(s) for s in (tmp/'delays').read_text().splitlines()] if (tmp/'delays').exists() else []
            count = int((tmp/'calls').read_text()) if (tmp/'calls').exists() else 0
            return result, count, delays

    def test_rate_limit_respects_numeric_retry_after(self):
        result, count, delays = self.run_build([(14, 'HTTP/2 429\nretry-after: 090'), (0, 'OK')])
        self.assertEqual((result.returncode, count), (0, 2))
        self.assertTrue(90 <= delays[0] <= 105, delays)

    def test_excessive_retry_after_stops_without_retrying_early(self):
        result, count, delays = self.run_build([(14, 'HTTP/2 429\nRetry-After: 99999999999999999999')])
        self.assertEqual((result.returncode, count, delays), (14, 1, []))

    def test_permanent_download_errors_are_not_transient(self):
        for status in (401, 403, 404):
            with self.subTest(status=status):
                message = f"Could not GET 'https://example.invalid/a'. Received status code {status}"
                result, count, delays = self.run_build([(14, message)])
                self.assertEqual((result.returncode, count, delays), (14, 1, []))

    def test_gradle_server_error_still_retries(self):
        result, count, delays = self.run_build([(14, 'Received status code 503'), (0, 'OK')])
        self.assertEqual((result.returncode, count, delays), (0, 2, [10]))

    def test_rate_limit_recovers_after_three_failures(self):
        denial = (14, 'Received status code 429 from server: Too Many Requests')
        result, count, delays = self.run_build([denial]*3+[(0, 'success')])
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(count, 4)
        for delay, base in zip(delays, (30, 60, 120)):
            self.assertTrue(base <= delay <= base+15, delays)
        self.assertEqual(len(delays), 3)

    def test_rate_limit_exhaustion_stays_failed(self):
        result, count, delays = self.run_build([(14, 'HTTP 429 Too Many Requests')])
        self.assertEqual(result.returncode, 14)
        self.assertEqual(count, 5)
        self.assertEqual(len(delays), 4)

    def test_real_compile_failure_is_not_retried(self):
        result, count, delays = self.run_build([(2, 'error: invalid C++ source')])
        self.assertEqual(result.returncode, 2)
        self.assertEqual(count, 1)
        self.assertEqual(delays, [])

    def test_explicit_retry_budget_is_respected(self):
        result, count, delays = self.run_build([(14, 'HTTP 429 Too Many Requests')], 1)
        self.assertEqual(result.returncode, 14)
        self.assertEqual(count, 1)
        self.assertEqual(delays, [])


class AndroidSdkInstallTests(unittest.TestCase):
    def test_sdk_install_retries_and_propagates_failure(self):
        packages = ['platform-tools', 'platforms;android-36', 'ndk;27.2.12479018']
        for failures, attempts, status in [(0, 1, 0), (1, 2, 0), (3, 3, 7)]:
            with self.subTest(failures=failures), tempfile.TemporaryDirectory() as folder:
                tmp = Path(folder)
                for name, body in {
                    'sdkmanager': """echo attempt >> calls
printf '%s\\n' "$@" >> args
if (( $(wc -l < calls) <= FAILURES )); then exit 7; fi""",
                    'sleep': 'echo "$1" >> delays',
                }.items():
                    (tmp/name).write_text('#!/usr/bin/env bash\n' + body + '\n')
                    (tmp/name).chmod(0o755)
                env = dict(os.environ, PATH=folder + os.pathsep + os.environ['PATH'],
                           FAILURES=str(failures))
                result = subprocess.run(['bash', ROOT/'tools/ci/install_android_sdk.sh', *packages],
                                        cwd=tmp, env=env, capture_output=True, text=True, timeout=5)
                self.assertEqual(result.returncode, status, result.stderr)
                self.assertEqual((tmp/'args').read_text().splitlines(), packages * attempts)
                delays = tmp/'delays'
                self.assertEqual(delays.read_text().splitlines() if delays.exists() else [],
                                 ['10', '20'][:attempts - 1])


class EmulatorWrapperTests(unittest.TestCase):
    def run_wrapper(self, abi='x86_64', frozen=False, unstable=False, failure=False, missing=False, avd_failure=False, empty_avd=False, stubborn=False, catalog_policy='strict', probe_log='PASS: HTTPS catalog probe; certificate validated; HTTP 200'):
        with tempfile.TemporaryDirectory() as folder:
            tmp = Path(folder)
            bin_dir = tmp/'bin'
            bin_dir.mkdir()
            emulator_dir = tmp/'sdk/emulator'
            emulator_dir.mkdir(parents=True)
            marker = tmp/'emulator.json'
            log = tmp/'tools.log'
            def script(path, body):
                path.write_text(body)
                path.chmod(0o755)
            script(bin_dir/'sdkmanager', '#!/usr/bin/env bash\nexit 0\n')
            script(bin_dir/'avdmanager', '''#!/usr/bin/env bash
printf "%s\\n" "$*" >> "$TEST_LOG"
[[ "$TEST_AVD_FAILURE" == 0 ]] || { echo 'fixture AVD failure' >&2; exit 7; }
[[ "$TEST_EMPTY_AVD" == 0 ]] || exit 0
mkdir -p "$ANDROID_AVD_HOME/lmg-smoke.avd"
printf 'path=fixture\\n' > "$ANDROID_AVD_HOME/lmg-smoke.ini"
printf 'abi.type=fixture\\n' > "$ANDROID_AVD_HOME/lmg-smoke.avd/config.ini"
''')
            script(bin_dir/'sleep', '#!/usr/bin/env bash\nexit 0\n')
            script(bin_dir/'sudo', '#!/usr/bin/env bash\nexit 0\n')
            script(emulator_dir/'emulator', '''#!/usr/bin/env python3
import os, json, time, sys, signal
from pathlib import Path
keys = ['LD_LIBRARY_PATH', 'QT_PLUGIN_PATH', 'QT_QPA_PLATFORM_PLUGIN_PATH',
        'QML2_IMPORT_PATH', 'QML_IMPORT_PATH', 'QT_QPA_PLATFORM', 'QT_QPA_PLATFORMTHEME']
if any(key in os.environ for key in keys):
    print('contaminated Qt environment', flush=True); sys.exit(19)
if os.environ['TEST_FAILURE'] == '1':
    print('fixture emulator startup failure', flush=True); sys.exit(17)
Path(os.environ['TEST_MARKER']).write_text(json.dumps(sys.argv[1:]))
if os.environ['TEST_STUBBORN'] == '1': signal.signal(signal.SIGTERM, signal.SIG_IGN)
while True: time.sleep(0.01)
''')
            script(bin_dir/'adb', '''#!/usr/bin/env python3
import os, sys, time, signal
from pathlib import Path
args = ' '.join(sys.argv[1:])
with open(os.environ['TEST_LOG'], 'a') as f: f.write('adb '+args+'\\n')
if 'emu kill' in args and os.environ['TEST_STUBBORN'] == '1':
    signal.signal(signal.SIGTERM, signal.SIG_IGN)
    while True: time.sleep(0.1)
if 'getprop sys.boot_completed' in args:
    print('1' if Path(os.environ['TEST_MARKER']).exists() else '0')
elif 'getprop ro.build.version.sdk' in args:
    print('28' if os.environ['TEST_ABI'] == 'x86' else '35')
elif 'cmd overlay list' in args:
    sample = Path(os.environ['TEST_LOG']).read_text().count('cmd overlay list')
    print('[x] navigation.' + str(sample if os.environ['TEST_UNSTABLE'] == '1' else min(sample, 2)))
elif 'resolve-activity' in args:
    print('xyz.younglion.leominigames/org.qtproject.qt.android.bindings.QtActivity')
elif 'pidof' in args: print('123')
elif 'exec-out cat /data/local/tmp/lmg-' in args:
    commands = Path(os.environ['TEST_LOG']).read_text()
    tapped = commands.count('input tap 90 40') == 1
    rotation = commands.rsplit('settings put system user_rotation ', 1)[1][0] if 'settings put system user_rotation ' in commands else '0'
    label = 'Back' if tapped and os.environ['TEST_FROZEN'] == '0' else 'Settings'
    print(f'<hierarchy rotation="{rotation}"><node package="xyz.younglion.leominigames" content-desc="{label}" enabled="true" bounds="[70,20][110,60]"/></hierarchy>')
elif 'logcat -d' in args:
    probes = os.environ['TEST_PROBE_LOG'].split('|NEXT|')
    index = Path(os.environ['TEST_LOG']).read_text().count('tlsSmokeTest true') - 1
    print(probes[min(max(0, index), len(probes)-1)])
''')
            apk = tmp/'fixture.apk'
            if not missing: apk.write_bytes(b'control flow fixture only')
            env = dict(os.environ, PATH=str(bin_dir)+os.pathsep+os.environ['PATH'],
                       ANDROID_SDK_ROOT=str(tmp/'sdk'), TEST_MARKER=str(marker),
                       TEST_LOG=str(log), TEST_FAILURE='1' if failure else '0',
                       TEST_ABI=abi, TEST_UNSTABLE='1' if unstable else '0', TEST_FROZEN='1' if frozen else '0', TEST_STUBBORN='1' if stubborn else '0',
                       LMG_AVDMANAGER=str(bin_dir/'avdmanager'),
                       TEST_AVD_FAILURE='1' if avd_failure else '0',
                       TEST_EMPTY_AVD='1' if empty_avd else '0',
                       LMG_ANDROID_CATALOG_POLICY=catalog_policy,
                       TEST_PROBE_LOG=probe_log)
            for key in ('LD_LIBRARY_PATH','QT_PLUGIN_PATH','QT_QPA_PLATFORM_PLUGIN_PATH',
                        'QML2_IMPORT_PATH','QML_IMPORT_PATH','QT_QPA_PLATFORM','QT_QPA_PLATFORMTHEME'):
                env[key] = '/fixture/android/qt'
            result = subprocess.run(['bash', str(ROOT/'tools/ci/run_android_emulator_smoke.sh'),
                                     str(apk), abi, str(tmp/'out')], env=env,
                                    capture_output=True, text=True, timeout=12)
            return result, log.read_text() if log.exists() else '', json.loads(marker.read_text()) if marker.exists() else []

    def test_boot_and_tls_probe_for_supported_abis(self):
        for abi in ('x86', 'x86_64', 'universal'):
            with self.subTest(abi=abi):
                result, log, args = self.run_wrapper(abi)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn('certificate-validated HTTPS', result.stdout)
                self.assertEqual(log.count('input tap 90 40'), 2)
                self.assertIn('settings put system user_rotation 1', log)
                self.assertIn('settings put system user_rotation 3', log)
                self.assertIn('settings put system user_rotation 0', log)
                self.assertEqual('cmd overlay list' in log, abi != 'x86')
                self.assertIn('--device pixel_2', log)
                self.assertIn('--ez xyz.younglion.leominigames.tlsSmokeTest true', log)
                self.assertIn('5554', args)
                self.assertIn('-no-snapshot', args)

    def test_wait_for_stable_android_35_overlays_before_launch(self):
        result, log, _ = self.run_wrapper(abi='universal')
        self.assertEqual(result.returncode, 0, result.stderr)
        after_install = log.split('adb install -r', 1)[1].split('am start', 1)[0]
        self.assertGreaterEqual(after_install.count('cmd overlay list'), 5)
        self.assertNotIn('cmd overlay list', log.split('adb install -r', 1)[0])
        result, log, _ = self.run_wrapper(abi='universal', unstable=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('overlays', result.stderr)
        self.assertNotIn('am start', log)

    def test_live_but_frozen_ui_fails_before_catalog(self):
        result, log, _ = self.run_wrapper(frozen=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('input tap 90 40', log)
        self.assertNotIn('tlsSmokeTest true', log)

    def test_dns_retry_is_bounded_and_requires_fresh_tls_result(self):
        dns = 'FAIL: HTTPS catalog probe: Host leominigames.younglion.xyz not found HTTP 0 encrypted= false server='
        ok = 'PASS: HTTPS catalog probe; certificate validated; HTTP 200'
        result, log, _ = self.run_wrapper(probe_log=dns+'|NEXT|'+ok)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(log.count('tlsSmokeTest true'), 2)
        result, log, _ = self.run_wrapper(catalog_policy='pr', probe_log=dns)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(log.count('tlsSmokeTest true'), 3)
        tls = 'FAIL: HTTPS catalog probe: certificate invalid HTTP 0 encrypted= false'
        result, log, _ = self.run_wrapper(probe_log=tls+'|NEXT|'+ok)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(log.count('tlsSmokeTest true'), 1)

    def test_known_verified_catalog_denial_is_pr_only_and_reported(self):
        denial = 'FAIL: HTTPS catalog probe: server replied with status code 403 HTTP 403 encrypted= true server= LiteSpeed content-type= text/html'
        result, _, _ = self.run_wrapper(catalog_policy='pr', probe_log=denial)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('Catalog availability NOT validated', result.stdout)
        self.assertNotIn('completed a certificate-validated HTTPS catalog request', result.stdout)
        result, _, _ = self.run_wrapper(probe_log=denial)
        self.assertNotEqual(result.returncode, 0, result.stderr)

    def test_pr_cannot_ignore_tls_or_other_http_failures(self):
        for log in (
            'FAIL: TLS backend unavailable',
            'FAIL: HTTPS catalog probe: denied HTTP 403 encrypted= false server= LiteSpeed',
            'FAIL: HTTPS catalog probe: denied HTTP 403 encrypted= true server= Other',
            'FAIL: HTTPS catalog probe: outage HTTP 503 encrypted= true server= LiteSpeed',
        ):
            with self.subTest(log=log):
                result, _, _ = self.run_wrapper(catalog_policy='pr', probe_log=log)
                self.assertNotEqual(result.returncode, 0, result.stderr)

    def test_dead_emulator_reports_startup_error_without_boot_timeout(self):
        result, _, _ = self.run_wrapper(failure=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('exited before boot', result.stderr)
        self.assertIn('fixture emulator startup failure', result.stderr)

    def test_hung_adb_shutdown_and_sigterm_ignored_emulator_are_bounded(self):
        result, log, args = self.run_wrapper(stubborn=True)
        self.assertEqual(result.returncode,0,result.stderr)
        self.assertIn('certificate-validated HTTPS',result.stdout)
        self.assertIn('emu kill',log)
        self.assertIn('5554',args)

    def test_missing_apk_fails_before_sdk_install(self):
        result, log, _ = self.run_wrapper(missing=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('APK not found', result.stderr)
        self.assertEqual(log, '')

    def test_failed_or_empty_avd_never_starts_emulator(self):
        for flags in ({'avd_failure': True}, {'empty_avd': True}):
            result, log, args = self.run_wrapper(**flags)
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(args, [])
            self.assertNotIn('adb ', log)
            self.assertTrue('fixture AVD failure' in result.stderr or 'usable configuration' in result.stderr)


class RoadmapReferenceTests(unittest.TestCase):
    def test_repository_links_are_current(self):
        result = subprocess.run([sys.executable, str(ROOT/'tools/sync_roadmap_refs.py'), '--check'],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_sync_and_reject_invalid_parent(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            tool = root/'tools/sync_roadmap_refs.py'
            tool.parent.mkdir()
            tool.write_text((ROOT/'tools/sync_roadmap_refs.py').read_text(encoding='utf-8'), encoding='utf-8')
            (root/'ARCHITECTURE.md').write_text(
                '# Architecture\n\n## 1.0 Parent\n\nContract\n\n### 1.1 Child\n\nAcceptance\n',
                encoding='utf-8')
            roadmap = root/'ROADMAP.md'
            roadmap.write_text(
                '[the shared architecture preamble](ARCHITECTURE.md#L1-L1)\n'
                '- [ ] 1.0 Parent — [Architecture L1–L1](ARCHITECTURE.md#L1-L1)\n'
                '  - [ ] 1.1 Child — [Architecture L1–L1](ARCHITECTURE.md#L1-L1)\n',
                encoding='utf-8')
            command = [sys.executable, str(tool)]
            self.assertNotEqual(subprocess.run(command+['--check'], capture_output=True).returncode, 0)
            subprocess.run(command, check=True, capture_output=True)
            self.assertEqual(subprocess.run(command+['--check'], capture_output=True).returncode, 0)
            self.assertIn('ARCHITECTURE.md#L7-L9', roadmap.read_text(encoding='utf-8'))
            roadmap.write_text(roadmap.read_text(encoding='utf-8').replace('- [ ] 1.0', '- [x] 1.0'),
                               encoding='utf-8')
            invalid = subprocess.run(command+['--check'], capture_output=True, text=True)
            self.assertNotEqual(invalid.returncode, 0)
            self.assertIn('parent checkbox disagrees', invalid.stderr)


if __name__ == '__main__':
    unittest.main()
