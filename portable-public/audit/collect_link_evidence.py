"""Tie rebuilt Windows binaries, linker map, and PE import tables to vcpkg recipes, Qt, Rust, and source bundles."""

import argparse
from hashlib import file_digest
import json
from pathlib import Path
import re
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from Pack import OCR


def sha256(path: Path):
    with path.open("rb") as stream:
        return file_digest(stream, "sha256").hexdigest()


def parse_pe_imports(path: Path):
    data = path.read_bytes()
    if data[:2] != b"MZ":
        raise ValueError(f"Not a PE binary: {path}")
    pe_offset = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe_offset:pe_offset + 4] != b"PE\x00\x00":
        raise ValueError(f"Invalid PE signature: {path}")
    num_sections = struct.unpack_from("<H", data, pe_offset + 6)[0]
    opt_size = struct.unpack_from("<H", data, pe_offset + 20)[0]
    opt_start = pe_offset + 24
    magic = struct.unpack_from("<H", data, opt_start)[0]
    if magic != 0x20B:  # PE32+
        raise ValueError(f"Expected PE32+ binary: {path}")
    import_rva, import_size = struct.unpack_from("<II", data, opt_start + 120)
    sec_start = opt_start + opt_size
    sections = []
    for i in range(num_sections):
        off = sec_start + i * 40
        vsize, va, rsize, raw = struct.unpack_from("<IIII", data, off + 8)
        sections.append((va, max(vsize, rsize), raw))

    def rva_to_off(rva: int):
        for va, span, raw in sections:
            if va <= rva < va + span:
                return raw + (rva - va)
        return None

    def read_cstr(off: int):
        end = data.find(b"\x00", off)
        return data[off:end].decode("ascii", "replace")

    dlls = []
    if import_rva and import_size:
        pos = rva_to_off(import_rva)
        while pos is not None and pos + 20 <= len(data):
            orig_first, ts, fwd, name_rva, first_thunk = struct.unpack_from("<IIIII", data, pos)
            if orig_first == 0 and name_rva == 0 and first_thunk == 0:
                break
            name_off = rva_to_off(name_rva)
            if name_off is not None:
                dlls.append(read_cstr(name_off))
            pos += 20
    return sorted(set(dlls), key=str.casefold)


def read_build_configuration(buildtrees, linkage, baseline_path, baseline):
    ffmpeg_log = buildtrees / "ffmpeg/build-x64-windows-static-rel-config.log"
    opencv_cache = buildtrees / "opencv4/config-x64-windows-static-rel-CMakeCache.txt.log"
    if ffmpeg_log.is_file() and opencv_cache.is_file():
        with ffmpeg_log.open(encoding="utf-8", errors="replace") as stream:
            flags = sorted(set(re.findall(r"--(?:enable|disable)-[a-zA-Z0-9_,.=-]+", stream.readline())))
        opencv_ipp = "WITH_IPP:BOOL=OFF" not in opencv_cache.read_text(encoding="utf-8", errors="replace")
        evidence = {"source": "build_logs"}
    else:
        if baseline is None:
            raise ValueError("FFmpeg and OpenCV build logs are missing. Supply a verified --baseline.")
        fields = ("library", "port", "sha256")
        old_inputs = {tuple(item[key] for key in fields) for item in baseline["linker_inputs"]}
        new_inputs = {tuple(item[key] for key in fields) for item in linkage}
        if old_inputs != new_inputs or not {"ffmpeg", "opencv4"} <= {item["port"] for item in linkage}:
            raise ValueError("Linked library names, packages or SHA-256 hashes differ from the baseline.")
        flags = baseline["ffmpeg_configure_switches"]
        opencv_ipp = baseline["opencv_ipp"]
        evidence = {"source": "verified_baseline", "baseline_sha256": sha256(baseline_path)}

    required = {"--enable-gpl", "--enable-libx264", "--enable-libx265"}
    if not required <= set(flags) or "--enable-nonfree" in flags or opencv_ipp is not False:
        raise ValueError("FFmpeg or OpenCV configuration does not match the reviewed release settings.")
    return flags, evidence


def main():
    cli = argparse.ArgumentParser()
    cli.add_argument("--source", required=True, type=Path)
    cli.add_argument("--build-dir", required=True, type=Path)
    cli.add_argument("--vcpkg-root", required=True, type=Path)
    cli.add_argument("--vcpkg-installed", required=True, type=Path)
    cli.add_argument("--vcpkg-buildtrees", type=Path)
    cli.add_argument("--qt-prefix", required=True, type=Path)
    cli.add_argument("--dep-dir", required=True, type=Path)
    cli.add_argument("--baseline", type=Path)
    args = cli.parse_args()

    source = args.source.resolve(strict=True)
    build = args.build_dir.resolve(strict=True)
    vcpkg_root = args.vcpkg_root.resolve(strict=True)
    vcpkg_installed = args.vcpkg_installed.resolve(strict=True)
    vcpkg_buildtrees = (args.vcpkg_buildtrees or (vcpkg_root / "buildtrees")).resolve()
    qt_prefix = args.qt_prefix.resolve(strict=True)
    dep_dir = args.dep_dir.resolve(strict=True)

    ninja = (build / "build.ninja").read_text(encoding="utf-8")
    rule = next(entry for entry in ninja.split("\n\n") if entry.startswith("build snow_shot\\snow_shot.exe:"))
    cache = (build / "CMakeCache.txt").read_text(encoding="utf-8")
    production_options = {}
    for name in ("SNOW_APPS_BUILD_TESTS", "SNOW_SHOT_BUILD_RUNTIME_TESTS", "SNOW_SHOT_RELEASE_PDB"):
        option = re.search(rf"^{name}:BOOL=(FALSE|OFF)$", cache, re.M)
        assert option, f"Unexpected release option: {name}"
        production_options[name] = option.group(1)
    assert "/DEBUG:NONE" in rule and "/DEBUG:FULL" not in rule

    link_line = next(line for line in rule.splitlines() if line.startswith("  LINK_LIBRARIES ="))
    library_paths = set(re.findall(r"vcpkg[^;\s\"]*[\\/]x64-windows-static[\\/]lib[\\/]([^\s\";]+\.lib)", link_line, re.I))
    owners = {}
    for info in (vcpkg_installed / "vcpkg/info").glob("*_x64-windows-static.list"):
        port = info.name.split("_", 1)[0]
        for line in info.read_text(encoding="utf-8").splitlines():
            relative = line.removeprefix("x64-windows-static/lib/").casefold()
            if relative.endswith(".lib"):
                owners[relative] = port
    linkage = []
    for name in sorted(library_paths):
        relative = name.replace("\\", "/")
        port = owners[relative.casefold()]
        file = vcpkg_installed / "x64-windows-static/lib" / relative
        linkage.append({"library": relative, "port": port, "sha256": sha256(file)})

    baseline = json.loads(args.baseline.read_text(encoding="utf-8")) if args.baseline else None
    flags, configuration_evidence = read_build_configuration(
        vcpkg_buildtrees, linkage, args.baseline, baseline
    )

    qt_prefix_pattern = re.escape(qt_prefix.name)
    qt_libraries = sorted(set(re.findall(
        rf"[\\/]{qt_prefix_pattern}[\\/](?:lib|plugins[\\/][^\\/\s]+)[\\/]([^\\/\s\"]+\.lib)",
        link_line, re.I)))
    if not qt_libraries:
        qt_libraries = sorted(set(re.findall(r"[\\/](Qt6[^\s\";]+\.lib|q[^\s\";]*\.lib)", link_line)))

    source_archive = dep_dir / "qt-everywhere-src-6.12.0.tar.xz"
    expected = json.loads((source / "scripts/qt-toolchain.json").read_text(encoding="utf-8"))["sourceArchiveSha256"]
    assert sha256(source_archive) == expected
    source_inventory = json.loads((dep_dir / "native-sources.json").read_text(encoding="utf-8"))
    for entry in source_inventory["sources"]:
        assert sha256(dep_dir / entry["file"]) == entry["sha256"], entry["name"]
    reviewed_ports = {entry["port"] for entry in source_inventory["sources"]}
    assert {entry["port"] for entry in linkage} <= reviewed_ports

    native_exe = build / "snow_shot/snow_shot.exe"
    source_maps = [path for path in build.rglob("snow_shot.map") if path.stat().st_size > 0]
    assert len(source_maps) == 1, "Expected one linker map for the rebuilt executable"
    source_map = source_maps[0]
    contributions = {}
    map_member = re.compile(r"^\s+[0-9a-f]{4}:[0-9a-f]+\s+.*\s+([A-Za-z0-9_.+-]+):[^:\s]+\s*$", re.I)
    with source_map.open(encoding="utf-8", errors="replace") as map_stream:
        for line in map_stream:
            match = map_member.match(line)
            if match is not None:
                key = match.group(1).casefold().removesuffix(".lib")
                contributions[key] = contributions.get(key, 0) + 1
    for item in linkage:
        item["map_symbol_rows"] = contributions.get(Path(item["library"]).stem.casefold(), 0)
    assert all(contributions.get(name, 0) > 0 for name in ("qt6core", "avcodec", "libx264", "x265-static"))
    qt_evidence = {name: contributions.get(Path(name).stem.casefold(), 0) for name in qt_libraries}
    with_symbols = sorted(item["library"] for item in linkage if item["map_symbol_rows"] > 0)
    without_symbols = sorted(item["library"] for item in linkage if item["map_symbol_rows"] == 0)

    helpers = {
        "bin/snow-shot-mcp.exe": build / "snow_shot/snow-shot-mcp.exe",
        "bin/snow-shot-updater.exe": build / "snow_shot/snow-shot-updater.exe",
        OCR.as_posix(): build / "portable-components/WindowsOcr.exe",
        OCR.with_name("snow-paragraph-layout.exe").as_posix():
            build / "paragraph-cargo/x86_64-pc-windows-msvc/release/snow-ocr-process.exe",
        "bin/crashpad_handler.exe": vcpkg_installed / "x64-windows-static/tools/crashpad/crashpad_handler.exe",
    }
    pe_imports = {"bin/snow_shot.exe": parse_pe_imports(native_exe)}
    for rel, file in helpers.items():
        pe_imports[rel] = parse_pe_imports(file)

    baseline_diff = None
    if baseline is not None:
        base = baseline
        base_inputs = {x["library"] for x in base.get("linker_inputs", [])}
        curr_inputs = {x["library"] for x in linkage}
        base_syms = {x["library"] for x in base.get("linker_inputs", []) if x.get("map_symbol_rows", 0) > 0}
        curr_syms = set(with_symbols)
        base_qt = set(base.get("qt_static_libraries_and_plugins", {}).keys())
        curr_qt = set(qt_evidence.keys())
        baseline_diff = {
            "baseline_vcpkg_inputs": len(base_inputs),
            "current_vcpkg_inputs": len(curr_inputs),
            "added_vcpkg_inputs": sorted(curr_inputs - base_inputs),
            "removed_vcpkg_inputs": sorted(base_inputs - curr_inputs),
            "baseline_vcpkg_with_symbols": len(base_syms),
            "current_vcpkg_with_symbols": len(curr_syms),
            "baseline_qt_count": len(base_qt),
            "current_qt_count": len(curr_qt),
            "added_qt": sorted(curr_qt - base_qt),
            "removed_qt": sorted(base_qt - curr_qt),
        }

    record = {
        "application_sha256": sha256(native_exe),
        "linker_map_sha256": sha256(source_map),
        "vcpkg_linker_inputs_count": len(linkage),
        "vcpkg_with_map_symbols_count": len(with_symbols),
        "vcpkg_without_map_symbols": without_symbols,
        "linker_inputs": linkage,
        "qt_static_libraries_and_plugins": qt_evidence,
        "qt_source_sha256": expected,
        "ffmpeg_configure_switches": flags,
        "opencv_ipp": False,
        "dependency_configuration_evidence": configuration_evidence,
        "helper_payload_sha256": {name: sha256(file) for name, file in helpers.items()},
        "pe_imports": pe_imports,
        "release_configuration": production_options,
        "baseline_comparison": baseline_diff,
    }
    (dep_dir / "native-link-evidence.json").write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8")
    print(f"PASS: linker map + PE imports, {len(linkage)} vcpkg inputs ({len(with_symbols)} with symbols), {len(qt_libraries)} Qt libs/plugins")


if __name__ == "__main__":
    main()
