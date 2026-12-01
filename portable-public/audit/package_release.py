"""Assemble source and native-dependency-sources ZIPs, verify all 3 ZIPs + EXEs for private paths/secrets, and write SHA256SUMS.txt."""

import argparse
from hashlib import file_digest
import json
from pathlib import Path, PurePosixPath
import re
import uuid
import zipfile


DEFAULT_GENERIC_REGEX = rb"[A-Za-z]:[/\\](?:Local|Users|DecryptedArea|OneDrive|Work|Projects|Dev)[^\x00\"\'\r\n<>|]{0,120}"


def sha256(file: Path):
    with file.open("rb") as stream:
        return file_digest(stream, "sha256").hexdigest()


def source_files(source: Path):
    translation = ("portable-public", "translation")
    development = {
        (*translation, "bin"), (*translation, "obj"),
        (*translation, "tests", "bin"), (*translation, "tests", "obj"),
    }
    for path in sorted(source.rglob("*")):
        parts = path.relative_to(source).parts
        if (path.is_file() and parts[0] != "build"
                and not {".git", "__pycache__"}.intersection(parts)):
            if not any(parts[:len(directory)] == directory for directory in development):
                if path.suffix not in {".pyc", ".pyo", ".map", ".tmp"}:
                    yield path, path.relative_to(source).as_posix()


def dependency_files(dep_dir: Path):
    for path in sorted(dep_dir.rglob("*")):
        if path.is_file():
            yield path, path.relative_to(dep_dir).as_posix()


def make_zip(release_dir: Path, name: str, entries, compression):
    path = release_dir / f"{name}.zip"
    if path.exists():
        raise FileExistsError(path)
    temporary = path.with_suffix(f".{uuid.uuid4().hex}.tmp")
    try:
        with zipfile.ZipFile(temporary, "x", compression, compresslevel=6 if compression else None) as archive:
            for source, relative in entries:
                archive.write(source, f"{name}/{relative}")
        temporary.rename(path)
    finally:
        temporary.unlink(missing_ok=True)
    return path


def load_forbidden(forbid_file: Path | None):
    values = []
    if forbid_file is not None:
        for line in forbid_file.read_text(encoding="utf-8").splitlines():
            v = line.strip()
            if v and not v.startswith("#"):
                values.append(v)
    expanded = []
    for v in values:
        expanded.append(v)
        if "\\" in v:
            expanded.append(v.replace("\\", "/"))
        elif "/" in v:
            expanded.append(v.replace("/", "\\"))
    return [val.lower().encode(enc) for val in set(expanded) for enc in ("utf-8", "utf-16le")]


def scan_bytes_for_leaks(data: bytes, label: str, forbid_tokens, check_generic_paths: bool):
    lowered = data.lower()
    for token in forbid_tokens:
        if token in lowered:
            raise ValueError(f"Forbidden secret/private string matched in {label}")
    if check_generic_paths:
        m8 = re.search(DEFAULT_GENERIC_REGEX, data, re.I)
        if m8:
            raise ValueError(f"Embedded local UTF-8 path detected in {label}")
        utf16_pat = rb"[A-Za-z]\x00:\x00[/\\]\x00(?:L\x00o\x00c\x00a\x00l\x00|U\x00s\x00e\x00r\x00s\x00|D\x00e\x00c\x00r\x00y\x00p\x00t\x00e\x00d\x00A\x00r\x00e\x00a\x00|O\x00n\x00e\x00D\x00r\x00i\x00v\x00e\x00)"
        m16 = re.search(utf16_pat, data, re.I)
        if m16:
            raise ValueError(f"Embedded local UTF-16LE path detected in {label}")


def verify_zip(path: Path, forbid_tokens, scan_generic_exes: bool):
    names = set()
    with zipfile.ZipFile(path) as archive:
        if archive.testzip() is not None:
            raise RuntimeError(f"CRC failure in {path}")
        for member in archive.infolist():
            name = PurePosixPath(member.filename)
            assert name.parts[0] == path.stem and not name.is_absolute() and ".." not in name.parts
            assert name not in names
            names.add(name)
            if member.is_dir():
                continue
            data = archive.read(member.filename)
            is_binary = member.filename.lower().endswith((".exe", ".dll"))
            is_portable_public = "portable-public/" in member.filename.replace("\\", "/")
            check_generic = scan_generic_exes and (
                is_binary or (is_portable_public and member.filename.endswith((".py", ".ps1", ".json", ".md", ".cmake")))
            )
            scan_bytes_for_leaks(data, f"{path.name}:{member.filename}", forbid_tokens, check_generic)
    print(f"PASS: {path.name}, {len(names)} ZIP members verified", flush=True)


def main():
    cli = argparse.ArgumentParser()
    cli.add_argument("--source", required=True, type=Path)
    cli.add_argument("--dep-dir", required=True, type=Path)
    cli.add_argument("--release-dir", required=True, type=Path)
    cli.add_argument("--forbid-file", type=Path)
    args = cli.parse_args()

    source = args.source.resolve(strict=True)
    dep_dir = args.dep_dir.resolve(strict=True)
    release_dir = args.release_dir
    release_dir.mkdir(parents=True, exist_ok=True)
    meta = json.loads((source / "portable-public/release-meta.json").read_text(encoding="utf-8"))
    base = meta["package_base"]

    portable = release_dir / f"{base}-windows-x64-portable.zip"
    linkage = json.loads((dep_dir / "native-link-evidence.json").read_text(encoding="utf-8"))
    payloads = {"bin/snow_shot.exe": linkage["application_sha256"], **linkage["helper_payload_sha256"]}
    with zipfile.ZipFile(portable) as artifact:
        for rel, expected in payloads.items():
            with artifact.open(f"{portable.stem}/{rel}") as executable:
                assert file_digest(executable, "sha256").hexdigest() == expected, rel

    source_zip = make_zip(release_dir, f"{base}-source", list(source_files(source)), zipfile.ZIP_DEFLATED)
    dep_zip = make_zip(release_dir, f"{base}-native-dependency-sources", list(dependency_files(dep_dir)), zipfile.ZIP_STORED)

    forbid_tokens = load_forbidden(args.forbid_file)
    outputs = [portable, source_zip, dep_zip]
    for archive in outputs:
        verify_zip(archive, forbid_tokens, scan_generic_exes=True)

    (release_dir / "SHA256SUMS.txt").write_text(
        "".join(f"{sha256(archive)}  {archive.name}\n" for archive in sorted(outputs)),
        encoding="utf-8",
    )
    print(f"PASS: wrote {release_dir / 'SHA256SUMS.txt'}")


if __name__ == "__main__":
    main()
