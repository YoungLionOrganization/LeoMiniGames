# SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
"""Test-only publisher evidence proposal. Never load a production key or catalog."""
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
import unittest


def openssl(*args):
    return subprocess.run(["openssl", *args], check=True, capture_output=True).stdout


class PublisherSignature(unittest.TestCase):
    package = b"synthetic RCC fixture"

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.keys = {}
        self.revoked = set()
        self.original = self.add_key("first")
        self.claim = dict(publisher="studio-a", key_id=self.original, game="fixture",
                          version="0.7.0", size=len(self.package),
                          digest=hashlib.sha256(self.package).hexdigest())

    def add_key(self, name):
        private = self.root / name
        public = self.root / (name + ".pub")
        openssl("genpkey", "-algorithm", "ED25519", "-out", private)
        der = openssl("pkey", "-in", private, "-pubout", "-outform", "DER")
        public.write_bytes(der)
        key_id = hashlib.sha256(der).hexdigest()
        self.keys[("studio-a", key_id)] = public
        return key_id

    def sign(self, claim, name="first"):
        message = self.root / "payload"
        message.write_bytes(payload(claim))
        return openssl("pkeyutl", "-sign", "-rawin", "-inkey", self.root / name, "-in", message)

    def verify(self, claim, signature, package=package):
        if len(signature) != 64 or claim["size"] != len(package):
            return False
        if hashlib.sha256(package).hexdigest() != claim["digest"]:
            return False
        key_id = claim["key_id"]
        public = self.keys.get((claim["publisher"], key_id))
        if not public or key_id in self.revoked:
            return False
        if hashlib.sha256(public.read_bytes()).hexdigest() != key_id:
            return False
        message = self.root / "verify-payload"
        message.write_bytes(payload(claim))
        detached = self.root / "signature"
        detached.write_bytes(signature)
        try:
            openssl("pkeyutl", "-verify", "-rawin", "-pubin", "-keyform", "DER",
                    "-inkey", public, "-sigfile", detached, "-in", message)
        except subprocess.CalledProcessError:
            return False
        return True

    def test_canonical_bytes(self):
        claim = dict(self.claim, key_id="a" * 64, digest="b" * 64, size=123)
        expected = (b'["LeoMiniGames/test-only/Ed25519","rcc-v1","studio-a","' + b"a" * 64
                    + b'","fixture","0.7.0",123,"' + b"b" * 64 + b'"]')
        self.assertEqual(payload(claim), expected)

    def test_valid_signature(self):
        self.assertTrue(self.verify(self.claim, self.sign(self.claim)))

    def test_missing_or_invalid_signature_with_correct_digest(self):
        self.assertFalse(self.verify(self.claim, b""))
        self.assertFalse(self.verify(self.claim, bytes(64)))

    def test_changed_content_and_recomputed_digest(self):
        signature = self.sign(self.claim)
        changed = b"S" + self.package[1:]
        self.assertFalse(self.verify(self.claim, signature, changed))
        updated = dict(self.claim, digest=hashlib.sha256(changed).hexdigest())
        self.assertFalse(self.verify(updated, signature, changed))

    def test_signed_claim_must_match_bytes(self):
        for change in (dict(size=1), dict(digest="0" * 64)):
            claim = dict(self.claim, **change)
            self.assertFalse(self.verify(claim, self.sign(claim)))

    def test_identity_is_bound_to_signature(self):
        signature = self.sign(self.claim)
        for change in (dict(game="second"), dict(version="0.8.0"), dict(size=0),
                       dict(publisher="studio-b"), dict(key_id="unknown")):
            with self.subTest(change=change):
                self.assertFalse(self.verify(dict(self.claim, **change), signature))

    def test_unknown_publisher_cannot_supply_its_own_authority(self):
        other = dict(self.claim, publisher="studio-b")
        self.assertFalse(self.verify(other, self.sign(other)))

    def test_rotation_and_revocation(self):
        old = self.sign(self.claim)
        rotated = dict(self.claim, key_id=self.add_key("next"))
        new = self.sign(rotated, "next")
        self.assertTrue(self.verify(self.claim, old))
        self.assertTrue(self.verify(rotated, new))
        self.assertFalse(self.verify(rotated, old))
        self.revoked.add(self.original)
        self.assertFalse(self.verify(self.claim, old))
        self.assertTrue(self.verify(rotated, new))


def payload(claim):
    return json.dumps(["LeoMiniGames/test-only/Ed25519", "rcc-v1", claim["publisher"],
                       claim["key_id"], claim["game"], claim["version"], claim["size"],
                       claim["digest"]], separators=(",", ":"), ensure_ascii=True).encode("ascii")


if __name__ == "__main__":
    unittest.main()
