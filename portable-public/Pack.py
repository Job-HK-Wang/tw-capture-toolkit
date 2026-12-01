import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import tempfile
import uuid
import zipfile


ROOT = Path(__file__).resolve().parent.parent
META = json.loads((Path(__file__).with_name("release-meta.json")).read_text(encoding="utf-8"))
UPSTREAM_VERSION = META["upstream_version"]
VERSION = META["release_version"]
BASE = META["package_base"]
NAME = f"{BASE}-windows-x64-portable"
RUNTIME_VERSION = META["runtime_version"]
OCR_RUNTIME_VERSION = META["ocr_runtime_version"]
LAUNCHER = "SnowShot-翻譯版.exe"
OCR = Path(f"bin/assets/ocr/runtimes/{OCR_RUNTIME_VERSION}/windows-x64/snow-ocr-process-{OCR_RUNTIME_VERSION}-windows-x64.exe")
OCR_ASSETS_MANIFEST = ROOT / "snow_shot/packaging/snow-shot-ocr-asset-manifest.json"
QR_MODELS_CMAKE = ROOT / "cmake/FetchSnowShotQrModels.cmake"
SHUTTER_AUDIO = ROOT / "snow_shot/resources/audios/camera_shutter.mp3"


def sha256(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def sha512(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha512").hexdigest()


def file_copy(source, target):
    if not source.is_file():
        raise FileNotFoundError(source)
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(source, target)


def verify_and_stage_public_assets(payload, package):
    base_manifest = json.loads(OCR_ASSETS_MANIFEST.read_text(encoding="utf-8"))
    qr_text = QR_MODELS_CMAKE.read_text(encoding="utf-8")
    expected_qr = dict(re.findall(r'"([^"|]+)\|([0-9a-fA-F]{128})"', qr_text))
    if len(expected_qr) != 4:
        raise RuntimeError(f"Unable to parse expected QR hashes from {QR_MODELS_CMAKE}")
    for name, digest512 in expected_qr.items():
        src = payload / "bin/assets/qrcode" / name
        if not src.is_file() or sha512(src).lower() != digest512.lower():
            raise ValueError(f"Public QR asset verification failed: {src}")
        file_copy(src, package / "bin/assets/qrcode" / name)

    default_model = next(m for m in base_manifest["models"] if m["type"] == base_manifest["default_model"])
    model_id = default_model["id"]
    model_dir = package / "bin/assets/ocr/models" / model_id
    for entry in default_model["files"]:
        src = payload / "bin/assets/ocr/models" / model_id / entry["name"]
        if not src.is_file() or src.stat().st_size != entry["size"] or sha256(src).lower() != entry["sha256"].lower():
            raise ValueError(f"Public OCR model verification failed: {src}")
        file_copy(src, model_dir / entry["name"])
    (model_dir / ".complete.json").write_text(
        json.dumps({"schema": 1, "component": model_id}, separators=(",", ":")),
        encoding="utf-8",
    )

    paragraph_model = base_manifest["paragraph_model"]
    paragraph_model["delivery"] = "local-only"
    for entry in paragraph_model["files"]:
        entry.pop("url", None)
    return base_manifest


def stage_ocr_runtime_and_manifest(ocr_exe, package, base_manifest):
    target_exe = package / OCR
    file_copy(ocr_exe, target_exe)
    ocr_size = target_exe.stat().st_size
    ocr_sha = sha256(target_exe)

    runtime_dir = target_exe.parent
    runtime_manifest = {
        "schema": 1,
        "version": OCR_RUNTIME_VERSION,
        "platform": "windows-x64",
        "protocol": 8,
        "files": [
            {
                "name": target_exe.name,
                "size": ocr_size,
                "sha256": ocr_sha,
            }
        ],
        "recognition_backend": "Windows.Media.Ocr",
    }
    runtime_manifest_path = runtime_dir / "runtime-manifest.json"
    runtime_manifest_path.write_text(json.dumps(runtime_manifest, indent=2) + "\n", encoding="utf-8")
    (runtime_dir / ".complete.json").write_text(
        json.dumps({"schema": 1, "component": OCR_RUNTIME_VERSION}, separators=(",", ":")),
        encoding="utf-8",
    )

    asset_manifest = dict(base_manifest)
    asset_manifest["runtime"] = {
        "version": OCR_RUNTIME_VERSION,
        "platform": "windows-x64",
        "delivery": "windows-media-ocr",
        "protocol": runtime_manifest["protocol"],
        "files": [
            {
                "name": target_exe.name,
                "size": ocr_size,
                "sha256": ocr_sha,
            },
            {
                "name": "runtime-manifest.json",
                "size": runtime_manifest_path.stat().st_size,
                "sha256": sha256(runtime_manifest_path),
            },
        ],
    }
    (package / "bin/assets/ocr/asset-manifest.json").write_text(
        json.dumps(asset_manifest, indent=2) + "\n", encoding="utf-8"
    )


def pack(payload, translation, main, ocr, dotnet, output, native_payload, paragraph, crashpad, notices):
    archive = output / f"{NAME}.zip"
    output.mkdir(parents=True, exist_ok=True)
    if archive.exists():
        raise FileExistsError(archive)
    executable = main.read_bytes()
    fixture = "--mcp-fixture"
    if any(fixture.encode(encoding) in executable for encoding in ("utf-8", "utf-16le")):
        raise ValueError("The application contains test-only MCP fixtures. Build without -BuildTests.")
    if "windows-media-ocr".encode("utf-16le") not in executable:
        raise ValueError("Rebuild Snow Shot with the Windows Media OCR runtime manifest support.")
    del executable
    with tempfile.TemporaryDirectory(prefix="snow-shot-pack-", dir=output) as work:
        package = Path(work) / NAME
        base_manifest = verify_and_stage_public_assets(payload, package)
        file_copy(SHUTTER_AUDIO, package / "bin/audios/camera_shutter.mp3")
        file_copy(SHUTTER_AUDIO.with_name("SHUTTER-LICENSE.txt"),
                  package / "share/snow-shot/licenses/SHUTTER-LICENSE.txt")
        for helper in ("snow-shot-mcp.exe", "snow-shot-updater.exe"):
            file_copy(native_payload / helper, package / "bin" / helper)
        file_copy(crashpad, package / "bin/crashpad_handler.exe")
        file_copy(main, package / "bin/snow_shot.exe")
        stage_ocr_runtime_and_manifest(ocr, package, base_manifest)
        file_copy(paragraph, package / OCR.with_name("snow-paragraph-layout.exe"))
        file_copy(notices, package / "share/snow-shot/licenses/LICENSES.txt")
        qr_license = Path(__file__).parent / "dependencies/licenses/wechat-qrcode-LICENSE.txt"
        file_copy(qr_license, package / "share/snow-shot/licenses/WeChat-QRCode-LICENSE.txt")
        file_copy(translation / LAUNCHER, package / LAUNCHER)
        shutil.copytree(translation / "bin/translation", package / "bin/translation")
        for notice in ("LICENSE.txt", "ThirdPartyNotices.txt"):
            file_copy(dotnet / notice, package / "share/dotnet" / notice)
        (package / "bin/__data_directory").write_bytes(b"portable")
        file_copy(Path(__file__).with_name("README-PORTABLE.zh-TW.md"), package / "README.zh-TW.md")
        shortcut_script = Path(__file__).with_name("Create-StartMenuShortcut.ps1")
        file_copy(shortcut_script, package / shortcut_script.name)

        files = [
            {"path": path.relative_to(package).as_posix(), "size": path.stat().st_size, "sha256": sha256(path)}
            for path in sorted(package.rglob("*")) if path.is_file()
        ]
        manifest = {"schema": 1, "platform": "windows-x64", "version": VERSION,
                    "variant": "portable", "files": files}
        (package / "snow-shot-installation.json").write_text(
            json.dumps(manifest, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        candidate = output / f".{archive.name}.{uuid.uuid4().hex}.tmp"
        try:
            with zipfile.ZipFile(candidate, "x", zipfile.ZIP_DEFLATED, compresslevel=6) as zipped:
                for file in sorted(package.rglob("*")):
                    if file.is_file():
                        zipped.write(file, Path(NAME) / file.relative_to(package))
            with zipfile.ZipFile(candidate) as zipped:
                if zipped.testzip() is not None:
                    raise RuntimeError("ZIP verification failed")
            candidate.rename(archive)
        finally:
            candidate.unlink(missing_ok=True)
    print(f"{sha256(archive)}  {archive.name}")


if __name__ == "__main__":
    cli = argparse.ArgumentParser()
    for flag in ("payload", "translation", "main", "ocr", "dotnet", "output", "native-payload",
                 "paragraph", "crashpad", "notices"):
        cli.add_argument(f"--{flag}", required=True, type=Path)
    pack(**vars(cli.parse_args()))
