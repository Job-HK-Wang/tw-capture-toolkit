"""Compare the Qt source worktree used by this build against the verified archive."""

import argparse
import difflib
from hashlib import sha256
import json
from pathlib import Path, PurePosixPath
import shutil
import tarfile


MODULES = {"qtbase", "qtsvg", "qttools", "qttranslations"}


def audit_qt(archive: Path, qt_source: Path, out_dir: Path):
    out_dir.mkdir(parents=True, exist_ok=True)
    modified_root = out_dir / "qt-modified-files"
    if modified_root.exists():
        shutil.rmtree(modified_root)

    changes = []
    found = set()
    patches = []
    with tarfile.open(archive, "r|xz") as upstream:
        for entry in upstream:
            file = PurePosixPath(entry.name)
            parts = file.parts[1:]
            if not parts or parts[0] not in MODULES:
                continue
            relative = "/".join(parts)
            found.add(relative)
            if not entry.isfile():
                continue
            local = qt_source.joinpath(*parts)
            if not local.is_file():
                changes.append({"path": relative, "status": "missing"})
                continue
            original = upstream.extractfile(entry).read()
            current = local.read_bytes()
            if original == current:
                continue
            changes.append({
                "path": relative,
                "status": "changed",
                "upstream_sha256": sha256(original).hexdigest(),
                "used_sha256": sha256(current).hexdigest(),
            })
            dest = modified_root.joinpath(*parts)
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(local, dest)
            try:
                original_lines = original.decode("utf-8").splitlines(keepends=True)
                current_lines = current.decode("utf-8").splitlines(keepends=True)
            except UnicodeDecodeError:
                continue
            patches.append("".join(difflib.unified_diff(
                original_lines, current_lines, fromfile="a/" + relative, tofile="b/" + relative, n=4)))
    for module in sorted(MODULES):
        for path in sorted((qt_source / module).rglob("*")):
            relative = path.relative_to(qt_source).as_posix()
            if path.is_file() and relative not in found:
                changes.append({"path": relative, "status": "added"})

    (out_dir / "qt-source-worktree-diff.json").write_text(
        json.dumps(changes, indent=2) + "\n", encoding="utf-8")
    (out_dir / "qt-source-worktree.patch").write_text(
        "".join(patches), encoding="utf-8", newline="\n")
    print(f"Compared {len(found)} source tree entries across four Qt modules. Differences: {len(changes)}.")


def main():
    cli = argparse.ArgumentParser()
    cli.add_argument("--archive", required=True, type=Path)
    cli.add_argument("--qt-source", required=True, type=Path)
    cli.add_argument("--out-dir", required=True, type=Path)
    args = cli.parse_args()
    audit_qt(args.archive.resolve(strict=True), args.qt_source.resolve(strict=True), args.out_dir)


if __name__ == "__main__":
    main()
