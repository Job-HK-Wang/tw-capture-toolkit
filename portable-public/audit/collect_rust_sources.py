"""Collect the Rust registry packages from compiler dep-info and pack Rust stdlib sources."""

import argparse
from hashlib import file_digest
import json
from pathlib import Path
import re
import shutil
import tarfile
import tomllib
import zipfile


PATTERN = re.compile(r"(?:[/\\]registry[/\\]src[/\\][^/\\\s]+|/cargo-registry)[/\\]([^/\\\s]+)")
LOCKFILES = (
    "snow-crates/Cargo.lock",
    "snow_rust_ffi/Cargo.lock",
    "snow_draw_engine_qt/Cargo.lock",
    "snow_shot/rust/snow-shot-updater/Cargo.lock",
    "snow_shot/rust/snow-shot-mcp/Cargo.lock",
)


def digest(path: Path):
    with path.open("rb") as stream:
        return file_digest(stream, "sha256").hexdigest()


def collect_stdlib(rustup_dir: Path, out_dir: Path, inventory: Path | None):
    toolchains = sorted(rustup_dir.glob("toolchains/*"))
    dest = out_dir / "rust-stdlib"
    dest.mkdir(parents=True, exist_ok=True)
    records = []
    if inventory is not None:
        entries = json.loads(inventory.read_text(encoding="utf-8"))
        for entry in entries:
            name = entry["archive"]
            if Path(name).name != name or not re.fullmatch(r"rust-src-[0-9a-z.]+\.tar\.xz", name):
                raise ValueError("Invalid Rust stdlib archive name")
            source = inventory.parent / name
            if digest(source) != entry["sha256"]:
                raise ValueError(f"Rust stdlib checksum mismatch: {name}")
            target = dest / name
            if source.resolve() != target.resolve():
                shutil.copyfile(source, target)
            records.append({**entry, "file": target.relative_to(out_dir).as_posix()})
        if len(records) != len({record["rust_build_commit"] for record in records}):
            raise ValueError("Duplicate Rust source build commits")
        (dest / "inventory.json").write_text(
            json.dumps(entries, indent=2) + "\n", encoding="utf-8"
        )
    for tc in (() if records else toolchains):
        rust_src = tc / "lib/rustlib/src/rust/library"
        if not rust_src.is_dir():
            continue
        tar_path = dest / f"{tc.name}-rust-src-library.tar.gz"
        with tarfile.open(tar_path, "w:gz") as tar:
            tar.add(rust_src, arcname=f"{tc.name}/library")
        records.append({
            "toolchain": tc.name,
            "file": tar_path.relative_to(out_dir).as_posix(),
            "sha256": digest(tar_path),
        })
    if not records:
        raise FileNotFoundError("The required Rust standard library sources were not supplied")
    (dest / "SHA256SUMS.txt").write_text(
        "".join(f"{r['sha256']}  {Path(r['file']).name}\n" for r in records),
        encoding="utf-8",
    )
    return records


def main():
    cli = argparse.ArgumentParser()
    cli.add_argument("--source", required=True, type=Path)
    cli.add_argument("--build-dir", required=True, type=Path)
    cli.add_argument("--cargo-cache", required=True, type=Path)
    cli.add_argument("--rustup-dir", required=True, type=Path)
    cli.add_argument("--out-dir", required=True, type=Path)
    cli.add_argument("--stdlib-inventory", type=Path)
    args = cli.parse_args()

    source = args.source.resolve(strict=True)
    build_dir = args.build_dir.resolve(strict=True)
    cache = args.cargo_cache.resolve(strict=True)
    rustup_dir = args.rustup_dir.resolve(strict=True)
    out_dir = args.out_dir
    out_dir.mkdir(parents=True, exist_ok=True)

    observed = {}
    for directory in (build_dir / "cargo", build_dir / "paragraph-cargo"):
        if not directory.is_dir():
            raise FileNotFoundError(directory)
        for dependency in directory.rglob("*.d"):
            for item in set(PATTERN.findall(dependency.read_text(encoding="utf-8", errors="replace"))):
                observed.setdefault(item, set()).add(directory.name)

    registry = {}
    for lockfile in LOCKFILES:
        with (source / lockfile).open("rb") as stream:
            locked = tomllib.load(stream)
        for package in locked.get("package", []):
            if not package.get("source", "").startswith("registry+"):
                continue
            key = f"{package['name']}-{package['version']}"
            if key in registry and registry[key]["checksum"] != package["checksum"]:
                raise ValueError(f"Conflicting lock checksums: {key}")
            registry[key] = package

    archive_path = out_dir / "rust-registry-sources.zip"
    results = []
    with zipfile.ZipFile(archive_path, "w", zipfile.ZIP_STORED) as bundle:
        for key, evidence in sorted(observed.items()):
            package = registry[key]
            file = next(cache.glob(f"*/{key}.crate"))
            assert digest(file) == package["checksum"], key
            with tarfile.open(file) as archive:
                metadata = tomllib.loads(archive.extractfile(f"{key}/Cargo.toml").read().decode())
                data = metadata["package"]
                notices = [
                    member.name.removeprefix(key + "/")
                    for member in archive.getmembers()
                    if member.isfile() and re.search(r"(?:^|/)(?:LICENSE|LICENCE|COPYING|NOTICE|COPYRIGHT)", member.name, re.I)
                ]
            license_id = data.get("license") or f"License file: {data.get('license-file', 'see notice files')}"
            bundle.write(file, f"crates/{file.name}")
            results.append({
                "name": package["name"],
                "version": package["version"],
                "sha256": package["checksum"],
                "license": license_id,
                "license_files": notices,
                "compiler_dep_info": sorted(evidence),
            })
        bundle.writestr("rust-registry-inventory.json", json.dumps(results, indent=2) + "\n")
    (out_dir / "rust-registry-inventory.json").write_text(json.dumps(results, indent=2) + "\n", encoding="utf-8")
    stdlib = collect_stdlib(rustup_dir, out_dir, args.stdlib_inventory)
    print(f"PASS: {len(results)} compiler-observed registry packages + {len(stdlib)} stdlib archives verified and bundled")


if __name__ == "__main__":
    main()
