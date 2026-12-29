# SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
"""Verify an actual touch transition on the clean English Android CI image."""
import os
from pathlib import Path
import re
import subprocess
import sys
import time
import xml.etree.ElementTree as ET

from validate_android_logcat import APP_ID


def wait_for_button(label, output, rotation=None):
    for attempt in range(4):
        if attempt:
            time.sleep(0.5)
        remote = f'/data/local/tmp/lmg-{output.stem}-{attempt}.xml'
        dump = subprocess.run(['adb', 'shell', 'uiautomator', 'dump', remote], timeout=20)
        if dump.returncode:
            continue
        xml = subprocess.run(['adb', 'exec-out', 'cat', remote], capture_output=True, timeout=10)
        if xml.returncode:
            continue
        output.write_bytes(xml.stdout)
        try:
            root = ET.fromstring(xml.stdout)
        except ET.ParseError:
            continue
        if rotation is not None and root.get('rotation') != str(rotation):
            continue
        for node in root.iter('node'):
            if node.get('package') != APP_ID or node.get('enabled') != 'true':
                continue
            if label not in (node.get('content-desc'), node.get('text')):
                continue
            bounds = re.fullmatch(r'\[(\d+),(\d+)\]\[(\d+),(\d+)\]', node.get('bounds', ''))
            if bounds:
                left, top, right, bottom = map(int, bounds.groups())
                if right > left and bottom > top:
                    return (left + right) // 2, (top + bottom) // 2
    raise SystemExit(f'FAIL: no enabled {label} control in {APP_ID} ({output})')


def tap(point):
    x, y = point
    subprocess.run(['adb', 'shell', 'input', 'tap', str(x), str(y)], check=True, timeout=10)


def check_rotation(out):
    def setting(key, value):
        subprocess.run(['adb', 'shell', 'settings', 'put', 'system', key, str(value)],
                       check=True, timeout=10)

    setting('accelerometer_rotation', 0)
    setting('user_rotation', 1)
    tap(wait_for_button('Back', out / 'landscape.xml', 1))
    wait_for_button('Settings', out / 'landscape-library.xml', 1)
    setting('user_rotation', 3)
    wait_for_button('Settings', out / 'reverse-landscape.xml', 3)
    setting('user_rotation', 0)
    wait_for_button('Settings', out / 'portrait.xml', 0)
    print('PASS: landscape Back tap, reverse landscape and portrait on disposable AVD')


if __name__ == '__main__':
    out = Path(sys.argv[1])
    tap(wait_for_button('Settings', out / 'library.xml'))
    wait_for_button('Back', out / 'settings.xml')
    print('PASS: installed APK responded to a Settings tap and exposed Back')
    if os.environ.get('LMG_ROTATE_AVD') == '1':
        check_rotation(out)
