"""Publish verified GitHub downloads and signed native repositories without binary mirrors."""

import argparse
import json
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

import hashlib

def require(condition, message):
    if not condition:
        raise ValueError(message)

def command(*args):
    return subprocess.check_output(args, text=True)

def api(endpoint, *args):
    return json.loads(command("gh", "api", endpoint, *args))

def inspect_asset(path):
    require(path.is_file() and not path.is_symlink(), f"Unsafe asset: {path}")
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return {"size": path.stat().st_size, "sha256": digest.hexdigest()}

def load_metadata(tag):
    require(re.fullmatch(r"v[0-9]+\.[0-9]+\.[0-9]+", tag), "Expected stable version tag")
    metadata = json.loads(command("git", "show", f"{tag}:release/release.json"))
    assets = json.loads(command("git", "show", f"{tag}:release/assets.json"))
    require(metadata["tag"] == tag and metadata["version"] == tag[1:] and not metadata.get("prerelease"),
            "Tag does not match stable release metadata")
    require(assets["version"] == tag[1:], "Asset metadata version mismatch")
    names = [name.format(version=tag[1:]) for name in assets["expected_names"]]
    require(len(names) == len(set(names)) and all(re.fullmatch(r"[A-Za-z0-9._-]+", name) for name in names),
            "Invalid or duplicate asset allowlist")
    return metadata, assets, set(names)


def download(tag, directory, expected):
    repository = os.environ["GITHUB_REPOSITORY"]
    endpoint = f"repos/{repository}"
    local_sha = command("git", "rev-parse", f"{tag}^{{commit}}").strip()
    require(api(f"{endpoint}/commits/{tag}")["sha"] == local_sha,
            "Release tag differs from the checked-out commit")
    published = api(f"{endpoint}/releases/tags/{tag}")
    require(not published["draft"] and not published["prerelease"] and published["published_at"], "Release is not published")
    pages = api(f"{endpoint}/releases/{published['id']}/assets?per_page=100", "--paginate", "--slurp")
    assets = [asset for page in pages for asset in page]
    require(len(assets) == len(expected) and {asset["name"] for asset in assets} == expected,
            "Published asset set differs from the release allowlist")
    require(all(asset["state"] == "uploaded" and re.fullmatch(r"sha256:[0-9a-f]{64}", asset.get("digest") or "")
                for asset in assets), "Published asset checksums are unavailable")
    directory.mkdir(parents=True)
    command("gh", "release", "download", tag, "--repo", repository, "--pattern", "*", "--dir", str(directory))
    require({path.name for path in directory.iterdir()} == expected, "Downloaded asset set differs from the allowlist")
    for asset in assets:
        local = inspect_asset(directory / asset["name"])
        require(local["size"] == asset["size"] and "sha256:" + local["sha256"] == asset["digest"],
                f"Release asset failed verification: {asset['name']}")


class Bucket:
    def __init__(self):
        self.endpoint = os.environ["R2_ENDPOINT"]
        self.name = os.environ["R2_BUCKET_NAME"]
        require(re.fullmatch(r"https://[0-9a-f]{32}(?:\.[a-z]+)?\.r2\.cloudflarestorage\.com", self.endpoint),
                "R2_ENDPOINT must be a Cloudflare R2 account endpoint")
        require(self.name and os.environ.get("AWS_ACCESS_KEY_ID") and os.environ.get("AWS_SECRET_ACCESS_KEY"),
                "R2 bucket and credentials must be configured")

    def request(self, operation, key, *args, allow_error=None):
        result = subprocess.run(
            ["aws", "s3api", operation, "--endpoint-url", self.endpoint, "--bucket", self.name,
             "--key", key, "--output", "json", *args],
            text=True, capture_output=True, check=False,
        )
        if result.returncode:
            if allow_error and re.search(allow_error, result.stderr):
                return None
            raise ValueError(f"R2 {operation} failed for {key}: {result.stderr.strip()}")
        return json.loads(result.stdout or "{}")

    def put(self, path, key, metadata, *args):
        return self.request("put-object", key, "--body", str(path), "--if-none-match", "*",
                            "--metadata", json.dumps(metadata), *args,
                            allow_error=r"\((?:412|PreconditionFailed)\)")

    def upload(self, path, key):
        info = inspect_asset(path)
        properties = {"sha256": info["sha256"]}
        if self.put(path, key, properties) is not None:
            return
        current = self.request("head-object", key)
        require(current["ContentLength"] == info["size"] and current.get("Metadata", {}) == properties,
                f"Immutable R2 object differs: {key}")


STORE_KEY = "store/apps/leominigames/release.json"

def version_key(version):
    require(isinstance(version, str) and re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version), "Invalid store version")
    return tuple(map(int, version.split(".")))


def store_file(path, tag, public, github=False):
    name = path.name
    stem = name.removeprefix(f"LeoMiniGames-{tag}-")
    require(stem != name, "Unexpected store asset prefix")
    platform = ("Windows" if stem.startswith("Windows-") else
                "macOS" if stem.startswith("macOS-") else
                "Android" if stem.startswith("Android-") else
                "Source" if stem == "Source.zip" else "Linux")
    arch = next((a for a in ("x86_64-AVX2", "armeabi-v7a", "arm64-v8a", "x86_64",
                             "aarch64", "arm64", "ARM64", "universal", "x86")
                 if re.search(r"(?:^|-)" + re.escape(a) + r"(?:-|\.|$)", stem)), "any").lower()
    formats = ((".pkg.tar.zst", "Pacman"), (".tar.gz", "TAR.GZ"), (".AppImage", "AppImage"),
               (".flatpak", "Flatpak"), (".deb", "DEB"), (".rpm", "RPM"),
               (".apk", "APK"), (".dmg", "DMG"), (".zip", "ZIP"),
               (".exe", "EXE"), (".run", "RUN"))
    fmt = next((label for suffix, label in formats if name.endswith(suffix)), None)
    require(fmt is not None, f"Unsupported store asset: {name}")
    base = (f"https://github.com/YoungLionOrganization/LeoMiniGames/releases/download/{tag}" if github
            else f"{public}/leominigames/releases/{tag}/downloads")
    return {"name": name, "url": f"{base}/{name}",
            **inspect_asset(path), "platform": platform, "arch": arch, "format": fmt}


def publish_store(bucket, tag, assets, expected, commit, public, github=False):
    # This machine-owned pointer is separate from editorial metadata.json
    # (descriptions, screenshots and logos). No other app's metadata is touched.
    require(bucket.name == "younglion-packages", "Unexpected YoungLion store bucket")
    repository = os.environ["GITHUB_REPOSITORY"]
    release = api(f"repos/{repository}/releases/tags/{tag}")
    require(release["tag_name"] == tag and not release["draft"] and not release["prerelease"],
            "Store requires a published stable release")
    published = release["published_at"]
    require(isinstance(published, str) and re.fullmatch(r"\d{4}-\d{2}-\d{2}T.*Z", published),
            "Missing published release timestamp")
    files = [store_file(assets / name, tag, public, github) for name in sorted(expected)]
    if github:
        require(repository == "YoungLionOrganization/LeoMiniGames"
                and not api(f"repos/{repository}")["private"], "Expected public LeoMiniGames repository")
        pages = api(f"repos/{repository}/releases/{release['id']}/assets?per_page=100", "--paginate", "--slurp")
        remote = {a["name"]: a for page in pages for a in page}
        require(set(remote) == expected, "Published asset set differs from allowlist")
        for entry in files:
            item = remote[entry["name"]]
            require(item["state"] == "uploaded" and item["size"] == entry["size"]
                    and item.get("digest") == "sha256:" + entry["sha256"]
                    and item["browser_download_url"] == entry["url"],
                    f"GitHub asset not verified: {entry['name']}")
    else:
        for entry in files:
            key = f"leominigames/releases/{tag}/downloads/{entry['name']}"
            remote = bucket.request("head-object", key)
            require(remote["ContentLength"] == entry["size"] and
                    remote.get("Metadata", {}).get("sha256") == entry["sha256"],
                    f"Store asset not verified in R2: {key}")
    manifest = {"schema": 1, "id": "leominigames", "version": tag[1:],
                "date": published[:10], "release_commit": commit, "files": files}
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / "release.json"
        path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
        require(path.stat().st_size <= 65536, "Store manifest exceeds Worker limit")
        current = bucket.request("head-object", STORE_KEY, allow_error=r"\((?:404|NotFound|NoSuchKey)\)")
        if current is None:
            conditional = ["--if-none-match", "*"]
        else:
            prior = Path(directory) / "previous.json"
            require(current["ContentLength"] <= 65536, "Existing store manifest exceeds limit")
            bucket.request("get-object", STORE_KEY, "--if-match", current["ETag"], str(prior))
            old = json.loads(prior.read_text(encoding="utf-8"))
            require(old.get("schema") == 1 and old.get("id") == "leominigames", "Unexpected existing store manifest")
            if version_key(old["version"]) > version_key(manifest["version"]):
                print("Store already points to a newer version; no downgrade")
                return
            if old["version"] == manifest["version"]:
                require(old == manifest, "Published store version differs; refusing to replace immutable release identity")
                print("Store already points to the verified release")
                return
            conditional = ["--if-match", current["ETag"]]
        info = inspect_asset(path)
        result = bucket.request("put-object", STORE_KEY, "--body", str(path), *conditional,
                                "--content-type", "application/json", "--cache-control", "no-cache",
                                "--metadata", json.dumps({"sha256": info["sha256"], "release-commit": commit}),
                                allow_error=r"\((?:412|PreconditionFailed)\)")
        require(result is not None, "Concurrent store update; retry distribution")
        print(f"Store release manifest published: {STORE_KEY}")


def publish(tag, assets, native, metadata, expected):
    require({path.name for path in assets.iterdir()} == expected, "Assets differ from the release allowlist")
    require(native.is_dir() and {path.name for path in native.iterdir()} == {"apt", "rpm"},
            "Expected signed APT and RPM repositories")
    run = os.environ["GITHUB_RUN_ID"]
    attempt = os.environ["GITHUB_RUN_ATTEMPT"]
    require(run.isdecimal() and attempt.isdecimal(), "GitHub run and attempt must be numeric")
    public = os.environ["PACKAGE_REPOSITORY_URL"].rstrip("/")
    require(public == "https://packages.younglion.xyz",
            "PACKAGE_REPOSITORY_URL must be the YoungLion package domain")
    bucket = Bucket()
    require(bucket.name == "younglion-packages", "Unexpected YoungLion package bucket")
    prefix = f"leominigames/releases/{tag}"
    marker = f"{prefix}/distribution.json"
    commit = command("git", "rev-parse", f"{tag}^{{commit}}").strip()
    existing = bucket.request("head-object", marker, allow_error=r"\((?:404|NotFound|NoSuchKey)\)")
    if existing is not None:
        require(existing.get("Metadata", {}).get("release-commit") == commit,
                "Existing distribution marker belongs to a different commit")
        print(f"Distribution index: {public}/{marker}")
        publish_store(bucket, tag, assets, expected, commit, public,
                      github=existing.get("Metadata", {}).get("download-provider") == "github")
        return

    # A new signing attempt produces fresh signatures. Link only a complete snapshot.
    snapshot = f"{prefix}/native/{run}-{attempt}"
    # GitHub retains the verified full release assets. R2 stores only native repositories.
    require(os.environ["GITHUB_REPOSITORY"] == "YoungLionOrganization/LeoMiniGames"
            and not api("repos/YoungLionOrganization/LeoMiniGames")["private"], "Expected public repository")
    for path in sorted(native.rglob("*")):
        if path.is_dir() and not path.is_symlink():
            continue
        bucket.upload(path, f"{snapshot}/{path.relative_to(native).as_posix()}")

    index = {
        "tag": tag,
        "release_commit": commit,
        "downloads": f"https://github.com/YoungLionOrganization/LeoMiniGames/releases/download/{tag}/",
        "download_provider": "github",
        "apt": f"{public}/{snapshot}/apt/",
        "rpm": f"{public}/{snapshot}/rpm/",
    }
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / "distribution.json"
        path.write_text(json.dumps(index, indent=2) + "\n", encoding="utf-8")
        info = inspect_asset(path)
        identity = {"sha256": info["sha256"], "release-commit": commit, "download-provider": "github"}
        if bucket.put(path, marker, identity, "--content-type", "application/json") is None:
            current = bucket.request("head-object", marker)
            require(current.get("Metadata", {}).get("release-commit") == commit,
                    "Existing distribution marker belongs to a different commit")
    print(f"Distribution index: {public}/{marker}")
    publish_store(bucket, tag, assets, expected, commit, public, github=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("operation", choices=("download", "publish"))
    parser.add_argument("tag")
    parser.add_argument("assets", type=Path)
    parser.add_argument("--native", type=Path)
    args = parser.parse_args()
    metadata, _, expected = load_metadata(args.tag)
    require(args.tag == metadata["tag"], "Release tag differs from checked-out metadata")
    if args.operation == "download":
        download(args.tag, args.assets, expected)
    else:
        require(args.native, "Signed native package directory is required")
        publish(args.tag, args.assets, args.native, metadata, expected)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyError, TypeError) as error:
        sys.exit(f"Distribution blocked: {error}")
