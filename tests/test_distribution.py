"""Offline contract tests for published-release distribution."""
import hashlib
import importlib.util
import json
import os
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("distribute", ROOT / "tools/release/distribute.py")
dist = importlib.util.module_from_spec(spec)
spec.loader.exec_module(dist)


class DistributionTests(unittest.TestCase):
    def test_asset_digest_and_symlink_rejection(self):
        with tempfile.TemporaryDirectory() as tmp:
            asset = Path(tmp) / "asset"
            asset.write_bytes(b"test package")
            self.assertEqual(dist.inspect_asset(asset), {
                "size": 12, "sha256": hashlib.sha256(b"test package").hexdigest()})
            link = Path(tmp) / "link"
            link.symlink_to(asset)
            with self.assertRaises(ValueError):
                dist.inspect_asset(link)

    def test_tag_and_exact_metadata(self):
        metadata = {"tag": "v0.7.5", "version": "0.7.5", "prerelease": False}
        assets = {"version": "0.7.5", "expected_names": ["LeoMiniGames-v{version}-Source.zip"]}
        with patch.object(dist, "command", side_effect=[json.dumps(metadata), json.dumps(assets)]):
            self.assertEqual(dist.load_metadata("v0.7.5")[2], {"LeoMiniGames-v0.7.5-Source.zip"})
        with self.assertRaises(ValueError):
            dist.load_metadata("../main")
        assets["expected_names"].append(assets["expected_names"][0])
        with patch.object(dist, "command", side_effect=[json.dumps(metadata), json.dumps(assets)]):
            with self.assertRaises(ValueError):
                dist.load_metadata("v0.7.5")

    def test_store_assets_classify_platform_and_architecture(self):
        with tempfile.TemporaryDirectory() as tmp:
            for suffix, platform, arch, fmt in [
                ("Windows-x86_64-AVX2-Setup.exe", "Windows", "x86_64-avx2", "EXE"),
                ("Android-arm64-v8a.apk", "Android", "arm64-v8a", "APK"),
                ("Debian-13-arm64.deb", "Linux", "arm64", "DEB"),
                ("macOS-universal.dmg", "macOS", "universal", "DMG"),
                ("Arch-x86_64.pkg.tar.zst", "Linux", "x86_64", "Pacman"),
            ]:
                path = Path(tmp) / ("LeoMiniGames-v0.7.5-" + suffix)
                path.write_bytes(b"fixture")
                item = dist.store_file(path, "v0.7.5", "https://packages.younglion.xyz")
                self.assertEqual((item["platform"], item["arch"], item["format"]), (platform, arch, fmt))
                self.assertEqual(item["size"], 7)
                self.assertTrue(item["url"].endswith("/downloads/" + path.name))

    def test_store_publish_never_replaces_editorial_metadata_or_downgrades(self):
        with tempfile.TemporaryDirectory() as tmp, patch.dict(os.environ, {"GITHUB_REPOSITORY": "owner/repo"}):
            assets = Path(tmp)
            name = "LeoMiniGames-v0.7.5-Android-x86.apk"
            (assets / name).write_bytes(b"fixture")
            info = dist.inspect_asset(assets / name)
            calls = []
            class Bucket:
                name = "younglion-packages"
                def __init__(self):
                    self.previous = None
                def request(self, op, key, *args, **kwargs):
                    calls.append((op, key, args))
                    if key != dist.STORE_KEY:
                        self.assert_asset = key.endswith("/downloads/" + name)
                        return {"ContentLength": info["size"], "Metadata": {"sha256": info["sha256"]}}
                    if op == "head-object":
                        return None if self.previous is None else {"ContentLength": 100, "ETag": '"fixture"'}
                    if op == "get-object":
                        Path(args[-1]).write_text(json.dumps(self.previous))
                        return {}
                    if op == "put-object":
                        self.previous = json.loads(Path(args[args.index("--body")+1]).read_text())
                        return {}
                    raise AssertionError(op)
            bucket = Bucket()
            release = {"tag_name": "v0.7.5", "draft": False, "prerelease": False,
                       "published_at": "2026-12-03T10:00:00Z"}
            with patch.object(dist, "api", return_value=release):
                dist.publish_store(bucket, "v0.7.5", assets, {name}, "a"*40, "https://packages.younglion.xyz")
                self.assertEqual(bucket.previous["files"][0]["sha256"], info["sha256"])
                self.assertIn("--if-none-match", calls[-1][2])
                bucket.previous["version"] = "0.8.0"
                calls.clear()
                dist.publish_store(bucket, "v0.7.5", assets, {name}, "a"*40, "https://packages.younglion.xyz")
                self.assertFalse(any(op == "put-object" for op, _, _ in calls))
            self.assertTrue(all("metadata.json" not in key for _, key, _ in calls))

    def test_wrong_remote_tag_and_asset_set_fail_before_download(self):
        with tempfile.TemporaryDirectory() as tmp, patch.dict(os.environ, {"GITHUB_REPOSITORY": "owner/repo"}):
            out = Path(tmp) / "assets"
            with patch.object(dist, "command", return_value="a" * 40), patch.object(dist, "api", return_value={"sha": "b" * 40}):
                with self.assertRaises(ValueError):
                    dist.download("v0.7.5", out, {"file"})
            self.assertFalse(out.exists())
            with patch.object(dist, "command", return_value="a" * 40), patch.object(dist, "api", side_effect=[
                {"sha": "a" * 40}, {"draft": False, "prerelease": False, "published_at": "date", "id": 1}, [[{"name": "other"}]]]):
                with self.assertRaises(ValueError):
                    dist.download("v0.7.5", out, {"file"})
            self.assertFalse(out.exists())


if __name__ == "__main__":
    unittest.main()
