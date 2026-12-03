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
