#!/usr/bin/env python3
"""Validate candidate QtIFW versions and every advertised payload checksum."""
import argparse
import hashlib
import json
import re
import shutil
import subprocess
from pathlib import Path
import xml.etree.ElementTree as ET

ARCHES = ('x86_64', 'x86_64-AVX2', 'ARM64')


def digest(path, algorithm):
    with path.open('rb') as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b''):
            algorithm.update(chunk)
    return algorithm.hexdigest()


def expanded_size(archive):
    tool = shutil.which('7zz') or shutil.which('7za') or shutil.which('7z')
    if not tool:
        raise ValueError('7-Zip is required to verify QtIFW archives')
    result = subprocess.run([tool, 't', '-t7z', '-bd', '-bsp0', str(archive.resolve())],
                            capture_output=True, timeout=120, check=True)
    sizes = re.findall(rb'^Size:[ \t]+([0-9]+)\r?$', result.stdout, re.MULTILINE)
    if len(sizes) != 1:
        raise ValueError(f'{archive.name}: missing or ambiguous 7-Zip size')
    return int(sizes[0])


def manifest(directory, version, source_sha):
    if not re.fullmatch('[0-9a-f]{40}', source_sha):
        raise ValueError('invalid update source SHA')
    if (directory / 'windows').is_symlink():
        raise ValueError('unexpected update repository symlink')
    files = {}
    for path in (directory / 'windows').rglob('*'):
        if path.is_symlink():
            raise ValueError('unexpected update repository symlink')
        if path.is_file():
            files[path.relative_to(directory).as_posix()] = digest(path, hashlib.sha256())
    return {'schema': 1, 'version': version, 'source_sha': source_sha, 'sha256': files}


def verify(directory, version, source_sha, expected):
    if manifest(directory, version, source_sha) != expected:
        raise ValueError('update repository SHA-256 manifest mismatch')
    validate(directory, version)


def validate(directory, version):
    repositories = directory / 'windows'
    if {p.name for p in repositories.iterdir() if p.is_dir()} != set(ARCHES):
        raise ValueError('QtIFW architecture set differs from release policy')
    for arch in ARCHES:
        repository = repositories / arch
        tree = ET.parse(repository / 'Updates.xml')
        updates = tree.findall('PackageUpdate')
        if len(updates) != 1 or updates[0].findtext('Name') != 'xyz.younglion.leominigames':
            raise ValueError(f'{arch}: unexpected QtIFW component set')
        update = updates[0]
        if update.findtext('Version') != version:
            raise ValueError(f'{arch}: stale QtIFW component version')
        sizes = update.find('UpdateFile')
        if sizes is None or any(int(sizes.get(key, '0')) <= 0 for key in ('CompressedSize', 'UncompressedSize')):
            raise ValueError(f'{arch}: missing payload size metadata')
        archives = [name.strip() for name in (update.findtext('DownloadableArchives') or '').split(',') if name.strip()]
        if not archives or len(set(archives)) != len(archives):
            raise ValueError(f'{arch}: missing or duplicate payload archives')
        component = repository / 'xyz.younglion.leominigames'
        compressed = expanded = 0
        for name in archives:
            if Path(name).name != name or name in ('.', '..'):
                raise ValueError(f'{arch}: invalid archive name')
            archive = component / (version + name)
            if not archive.is_file() or archive.stat().st_size == 0:
                raise ValueError(f'{arch}: missing payload {archive.name}')
            sidecar = Path(str(archive) + '.sha1')
            expected = sidecar.read_text().strip().lower()
            if not re.fullmatch('[0-9a-f]{40}', expected):
                raise ValueError(f'{arch}: invalid payload checksum')
            if digest(archive, hashlib.sha1()) != expected:
                raise ValueError(f'{arch}: payload checksum mismatch')
            # repogen counts the downloaded SHA-1 sidecars in both totals.
            overhead = sidecar.stat().st_size
            compressed += archive.stat().st_size + overhead
            expanded += expanded_size(archive) + overhead
        for field, actual in [('CompressedSize', compressed), ('UncompressedSize', expanded)]:
            if int(sizes.get(field)) != actual:
                raise ValueError(f'{arch}: {field} differs from payload total {actual}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('directory', type=Path)
    parser.add_argument('--manifest', type=Path, required=True)
    parser.add_argument('--source-sha', required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2]
    version = json.loads((root/'release/release.json').read_text())['version']
    verify(args.directory, version, args.source_sha, json.loads(args.manifest.read_text()))
    print('PASS: three candidate QtIFW repositories, payload sizes and checksums')
