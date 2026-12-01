"""Inventory the installed native vcpkg recipes and collect their pinned source archives."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import file_digest
import json
import os
from pathlib import Path
import re
import shutil
from urllib.parse import urlsplit
from urllib.request import Request, urlopen


ALLOWED = {
    "github.com", "codeload.github.com", "raw.githubusercontent.com", "api.github.com",
    "release-assets.githubusercontent.com", "objects.githubusercontent.com", "www.ijg.org",
    "bitbucket.com", "bitbucket.org", "api.bitbucket.org", "code.videolan.org", "gitlab.com",
    "sourceforge.net", "downloads.sourceforge.net", "aomedia.googlesource.com",
    "chromium.googlesource.com", "linux-syscall-support.googlesource.com", "gitlab.arm.com",
}


def digest(path: Path, kind="sha256"):
    with path.open("rb") as stream:
        return file_digest(stream, kind).hexdigest()


def clean_name(text: str):
    return re.sub(r"[^a-zA-Z0-9._-]", "-", text)


def urls_and_name(location: str, label: str):
    if not location.startswith("git+"):
        parsed = urlsplit(location)
        name = label.rsplit("/", 1)[-1]
        urls = [
            location,
            location.replace("sourceforge.net/projects/", "downloads.sourceforge.net/project/")
            .replace("/files//", "/").replace("/files/", "/"),
        ]
        return clean_name(name or Path(parsed.path).name), list(dict.fromkeys(urls))
    root, ref = location[4:].rsplit("@", 1)
    if ref == "${ref}" and "videolan/x264" in root:
        ref = "31e19f92f00c7003fa115047ce50978bc98c3a0d"
    parsed = urlsplit(root)
    repo = parsed.path.strip("/")
    name = clean_name(f"{repo}-{ref}.tar.gz")
    host = parsed.hostname
    if host == "github.com":
        return name, [f"https://codeload.github.com/{repo}/tar.gz/{ref}", f"https://github.com/{repo}/archive/{ref}.tar.gz"]
    if host in {"gitlab.com", "code.videolan.org"}:
        base = f"https://{host}/{repo}/-/archive/{ref}"
        slug = repo.rsplit("/", 1)[-1]
        return name, [f"{base}/{slug}-{ref}.tar.gz", f"{base}/{slug}-{ref}.zip"]
    if host in {"bitbucket.org", "bitbucket.com"}:
        return name, [f"https://bitbucket.org/{repo}/get/{ref}.tar.gz", f"https://bitbucket.org/{repo}/get/{ref}.zip"]
    if host and host.endswith(".googlesource.com"):
        return name, [f"https://{host}/{repo}/+archive/{ref}.tar.gz"]
    raise ValueError(f"Unexpected source host: {host}")


def fetch(job, out_dir: Path, cached: dict, name_cache: dict):
    port, location, label, expected = job
    name, urls = urls_and_name(location, label)
    target = out_dir / "archives" / port / name
    target.parent.mkdir(parents=True, exist_ok=True)
    item = {"port": port, "upstream": location, "name": label, "urls": urls}
    if expected:
        item["expected_sha512"] = expected
    if target.is_file() and (not expected or digest(target, "sha512") == expected):
        return {**item, "file": target.relative_to(out_dir).as_posix(), "sha256": digest(target),
                "verification": "SHA-512 from vcpkg" if expected else "archive from pinned upstream commit"}
    if expected and expected in cached:
        shutil.copyfile(cached[expected], target)
        return {**item, "file": target.relative_to(out_dir).as_posix(), "sha256": digest(target),
                "verification": "SHA-512 from vcpkg"}
    if not expected and (port, name) in name_cache:
        shutil.copyfile(name_cache[(port, name)], target)
        return {**item, "file": target.relative_to(out_dir).as_posix(), "sha256": digest(target),
                "verification": "archive from pinned upstream commit"}

    errors = []
    for url in urls:
        if urlsplit(url).hostname not in ALLOWED:
            raise ValueError(f"Unexpected source host: {urlsplit(url).hostname}")
        temporary = target.with_suffix(target.suffix + ".tmp")
        try:
            request = Request(url, headers={"User-Agent": "SnowShot-source-audit/1"})
            with urlopen(request, timeout=45) as response, temporary.open("wb") as output:
                shutil.copyfileobj(response, output, length=1024 * 1024)
            if expected and digest(temporary, "sha512") != expected:
                errors.append("upstream archive SHA-512 mismatch")
                continue
            if not expected:
                with temporary.open("rb") as payload:
                    if payload.read(2) != b"\x1f\x8b":
                        errors.append("unexpected upstream archive format")
                        continue
            temporary.replace(target)
            return {**item, "file": target.relative_to(out_dir).as_posix(), "sha256": digest(target),
                    "verification": "SHA-512 from vcpkg" if expected else "archive from pinned upstream commit"}
        except (OSError, ValueError) as exc:
            errors.append(str(exc))
        finally:
            temporary.unlink(missing_ok=True)
    return {**item, "error": errors}


def main():
    cli = argparse.ArgumentParser()
    cli.add_argument("--source", required=True, type=Path)
    cli.add_argument("--vcpkg", required=True, type=Path)
    cli.add_argument("--vcpkg-installed", required=True, type=Path)
    cli.add_argument("--overlays", type=Path)
    cli.add_argument("--out-dir", required=True, type=Path)
    cli.add_argument("--download-cache", nargs="*", type=Path, default=[])
    args = cli.parse_args()

    source = args.source.resolve(strict=True)
    vcpkg = args.vcpkg.resolve(strict=True)
    vcpkg_installed = args.vcpkg_installed.resolve(strict=True)
    overlays = (args.overlays or (source / "cmake/vcpkg-overlay-ports")).resolve(strict=True)
    out_dir = args.out_dir
    out_dir.mkdir(parents=True, exist_ok=True)

    config_json = json.loads((source / "vcpkg-configuration.json").read_text(encoding="utf-8"))
    baseline_rev = config_json["default-registry"]["baseline"]

    status_path = vcpkg_installed / "vcpkg/status"
    active = []
    for paragraph in status_path.read_text(encoding="utf-8").strip().split("\n\n"):
        fields = dict(line.split(": ", 1) for line in paragraph.splitlines() if ": " in line)
        if fields.get("Status") == "install ok installed":
            keys_to_keep = ("Package", "Version", "Port-Version", "Architecture", "Feature", "Depends")
            active.append({key: fields[key] for key in keys_to_keep if key in fields})
    (out_dir / "vcpkg-installed.json").write_text(json.dumps(active, indent=2) + "\n", encoding="utf-8")

    installed = vcpkg_installed / "x64-windows-static/share"
    jobs = []
    for port in sorted({row["Package"] for row in active if row["Architecture"] == "x64-windows-static"}):
        # Build-only helpers provide no distributed runtime or static library.
        if port in {"vcpkg-gn", "vcpkg-tool-gn", "vcpkg-get-python-packages"}:
            continue
        metadata = json.loads((installed / port / "vcpkg.spdx.json").read_text(encoding="utf-8"))
        port_root = out_dir / "recipes" / port
        port_root.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(installed / port / "copyright", port_root / "copyright")
        baseline = vcpkg / "ports" / port
        if baseline.is_dir():
            shutil.copytree(baseline, port_root / "baseline-port", dirs_exist_ok=True)
        if (overlays / port).is_dir():
            shutil.copytree(overlays / port, port_root / "project-overlay", dirs_exist_ok=True)
        elif not baseline.is_dir():
            raise FileNotFoundError(f"No pinned recipe for {port}")
        for package in metadata["packages"]:
            location = package.get("downloadLocation", "")
            if not location.startswith(("https://", "git+https://")) or "github.com/Microsoft/vcpkg@" in location:
                continue
            label = package["name"]
            if port == "opencv4" and label.startswith("opencv-cache/ippicv/"):
                continue
            expected = next((v["checksumValue"] for v in package.get("checksums", []) if v["algorithm"] == "SHA512"), None)
            jobs.append((port, location, label, expected))

    jobs.extend([
        ("crashpad", "git+https://chromium.googlesource.com/crashpad/crashpad@7e0af1d4d45b526f01677e74a56f4a951b70517d", "crashpad", None),
        ("crashpad", "git+https://chromium.googlesource.com/chromium/mini_chromium@dce72d97d1c2e9beb5e206c6a05a702269794ca3", "mini_chromium", None),
    ])
    jobs = sorted(set(jobs), key=lambda item: (item[0], item[1], item[2]))
    needed = {job[3] for job in jobs if job[3]}
    cached = {}
    name_cache = {}
    dl_roots = [vcpkg / "downloads", *args.download_cache]
    for root in dl_roots:
        if not root.exists():
            continue
        for directory, subdirs, names in os.walk(root):
            subdirs[:] = [name for name in subdirs if name not in {"tools", "temp", "git-tmp", ".git"}]
            for name in names:
                if name.endswith((".part", ".exe", ".pkg.tar.zst")):
                    continue
                candidate = Path(directory) / name
                value = digest(candidate, "sha512")
                if value in needed:
                    cached[value] = candidate
                rel_parts = candidate.relative_to(root).parts
                if len(rel_parts) >= 2:
                    name_cache[(rel_parts[0], name)] = candidate
    print(f"Resolved {len(jobs)} upstream inputs; {len(cached)} have a local SHA-512 match.", flush=True)

    results = []
    with ThreadPoolExecutor(max_workers=6) as pool:
        for result in pool.map(lambda job: fetch(job, out_dir, cached, name_cache), jobs):
            results.append(result)
            print(f"{'OPEN' if 'error' in result else 'PASS'} {result['port']} {result['name']}", flush=True)
    if any("error" in r for r in results):
        raise RuntimeError("One or more vcpkg upstream sources failed verification.")
    (out_dir / "native-sources.json").write_text(
        json.dumps({"vcpkg_baseline": baseline_rev, "sources": results}, indent=2) + "\n", encoding="utf-8")
    print(f"{len(results)} inputs, {sum('file' in result for result in results)} locally verified", flush=True)


if __name__ == "__main__":
    main()
