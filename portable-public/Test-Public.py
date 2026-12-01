import argparse
import http.client
import json
import os
from pathlib import Path, PurePosixPath
import shutil
import subprocess
import sys
import time
import uuid
import zipfile
from urllib.parse import urlsplit

sys.dont_write_bytecode = True
from Pack import LAUNCHER, NAME, OCR, OCR_ASSETS_MANIFEST, RUNTIME_VERSION, VERSION, sha256


def read_config(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def validate_archive(archive, output):
    prefix = PurePosixPath(NAME)
    with zipfile.ZipFile(archive) as zipped:
        assert zipped.testzip() is None
        names = set()
        for name in zipped.namelist():
            path = PurePosixPath(name)
            assert path.parts[0] == NAME and len(path.parts) > 1
            assert not any(part in ("..", "", ".") or ":" in part or "\\" in part for part in path.parts)
            assert not (path.parts[:3] == (NAME, "bin", "portable"))
            assert not any(part.lower() in {"logs", "stamps", "pinned_windows_v2", ".git"} for part in path.parts)
            assert name.casefold() not in names
            names.add(name.casefold())
        zipped.extractall(output)
    root = output / prefix.name
    manifest = read_config(root / "snow-shot-installation.json")
    assert manifest["version"] == VERSION, f"Unexpected version: {manifest['version']}"
    inventory = {entry["path"]: entry for entry in manifest["files"]}
    actual = {path.relative_to(root).as_posix() for path in root.rglob("*") if path.is_file()}
    assert set(inventory) == actual - {"snow-shot-installation.json"}
    for name, entry in inventory.items():
        path = root / name
        assert path.stat().st_size == entry["size"] and sha256(path) == entry["sha256"]
    assert (root / "bin/portable").exists() is False
    deps = read_config(root / "bin/translation/Translation.deps.json")
    for framework in ("Microsoft.NETCore.App", "Microsoft.AspNetCore.App"):
        assert f"runtimepack.{framework}.Runtime.win-x64/{RUNTIME_VERSION}" in deps["libraries"]
    asset_manifest = read_config(root / "bin/assets/ocr/asset-manifest.json")
    assert asset_manifest["schema"] == 2
    runtime = asset_manifest["runtime"]
    assert runtime["delivery"] == "windows-media-ocr" and "archive" not in runtime
    runtime_dir = (root / OCR).parent
    runtime_marker = read_config(runtime_dir / ".complete.json")
    assert runtime_marker == {"schema": 1, "component": runtime["version"]}
    runtime_manifest = read_config(runtime_dir / "runtime-manifest.json")
    assert runtime_manifest["recognition_backend"] == "Windows.Media.Ocr"
    assert runtime_manifest["protocol"] == runtime["protocol"]
    assert {entry["name"] for entry in runtime["files"]} == {OCR.name, "runtime-manifest.json"}
    for entry in runtime["files"]:
        path = runtime_dir / entry["name"]
        assert sha256(path) == entry["sha256"] and path.stat().st_size == entry["size"]
    default_model = next(model for model in asset_manifest["models"]
                         if model["type"] == asset_manifest["default_model"])
    models = root / "bin/assets/ocr/models"
    marker = models / default_model["id"] / ".complete.json"
    assert read_config(marker) == {"schema": 1, "component": default_model["id"]}
    paragraph = asset_manifest["paragraph_model"]
    assert paragraph["delivery"] == "local-only"
    source_paragraph = read_config(OCR_ASSETS_MANIFEST)["paragraph_model"]
    assert paragraph["id"] == source_paragraph["id"]
    assert not (models / paragraph["id"]).exists()
    paragraph_file, = paragraph["files"]
    assert paragraph_file == {key: value for key, value in source_paragraph["files"][0].items()
                              if key != "url"}
    assert not any(PurePosixPath(path).name.casefold() == paragraph_file["name"].casefold()
                   or entry["sha256"] == paragraph_file["sha256"]
                   for path, entry in inventory.items())
    print(f"PASS: clean ZIP ({VERSION}), file inventory, SHA-256, OCR markers, optional model excluded, and bundled .NET / ASP.NET Core {RUNTIME_VERSION}", flush=True)
    return root


def post(endpoint, api_key, phrase):
    target = urlsplit(endpoint)
    assert target.hostname == "127.0.0.1"
    with_connection = http.client.HTTPConnection(target.hostname, target.port, timeout=118)
    try:
        body = json.dumps({"text": phrase, "source_lang": "EN", "target_lang": "ZH-HANT"})
        route = target.path + ("?" + target.query if target.query else "")
        with_connection.request("POST", route, body=body, headers={
            "Authorization": f"Bearer {api_key}", "Content-Type": "application/json",
        })
        response = with_connection.getresponse()
        return response.status, response.read().decode()
    finally:
        with_connection.close()


def test_launch(root, real_ollama):
    config = root / "bin/portable/config.json"
    trace = root.parent / "dotnet-host.log"
    environment = {k: v for k, v in os.environ.items() if not k.upper().startswith("DOTNET_ROOT")}
    environment.update(DOTNET_HOST_TRACE="1", DOTNET_HOST_TRACEFILE=str(trace))
    process = subprocess.Popen([str(root / LAUNCHER), "--autostart", f"--e2e-instance-id=github-{uuid.uuid4().hex}"],
                               cwd=root, env=environment, creationflags=subprocess.CREATE_NO_WINDOW)
    try:
        for _ in range(75):
            if process.poll() is not None:
                raise RuntimeError("Portable launcher stopped before the app started")
            try:
                result = read_config(config)
                if "theme_mode" in result.get("interface", {}):
                    break
            except (FileNotFoundError, json.JSONDecodeError):
                pass
            time.sleep(0.3)
        else:
            raise RuntimeError("Snow Shot did not initialize its configuration")

        assert result["interface"]["language"] == "zh_TW", f"Unexpected locale: {result['interface']['language']}"
        assert result["updates"]["mode"] == "manual", f"Unexpected update mode: {result['updates']['mode']}"
        launcher = result["floating_toolbar"]
        assert launcher["enabled"] and launcher["mode"] == "icon" and launcher["opacity"] == 50
        assert launcher["hide_during_capture"] and not result["mcp"]["enabled"]
        google, ollama = result["api_configuration"]["text_translation"]
        assert result["screenshot_translation"]["model"] == f"translation:{google['id']}"
        assert google["api_key"] != ollama["api_key"]
        for provider in (google, ollama):
            assert len(bytes.fromhex(provider["api_key"])) == 32
        assert urlsplit(google["endpoint"]).port == urlsplit(ollama["endpoint"]).port != 43871
        assert post(google["endpoint"], "invalid-test-bearer", "Hello")[0] == 403
        missing_endpoint = urlsplit(ollama["endpoint"])._replace(
            query="model=snowshot-test-missing%3Alatest"
        ).geturl()
        missing_code, missing_body = post(missing_endpoint, ollama["api_key"], "Hello")
        assert missing_code == 503, f"Unexpected response for a missing local model: HTTP {missing_code}"
        assert "本機 Ollama" in json.loads(missing_body).get("message", "")
        log = trace.read_text(encoding="utf-8", errors="replace").casefold()
        for module in ("hostfxr.dll", "coreclr.dll", "Microsoft.AspNetCore.dll"):
            assert str(root / "bin/translation" / module).casefold() in log
        print("PASS: starts without a config, generates local keys, uses a separate loopback port, keeps Google default, manual updates, and fails local Ollama safely", flush=True)
        if real_ollama:
            code, body = post(ollama["endpoint"], ollama["api_key"], "Please save the file to the local folder.")
            assert code == 200, f"Ollama returned HTTP {code}: {body}"
            translated = json.loads(body)["data"]
            assert any("\u4e00" <= char <= "\u9fff" for char in translated)
            print("PASS: real Ollama returned Chinese via the packaged launcher", flush=True)
        worker_test = Path(__file__).with_name("windows-ocr") / "test_worker.py"
        subprocess.run([sys.executable, "-B", str(worker_test), str(root / OCR)], check=True, cwd=root)
    finally:
        if process.poll() is None:
            subprocess.run(["taskkill", "/pid", str(process.pid), "/t", "/f"], check=False,
                           capture_output=True, creationflags=subprocess.CREATE_NO_WINDOW)
            process.wait(timeout=15)


if __name__ == "__main__":
    cli = argparse.ArgumentParser()
    cli.add_argument("archive", type=Path)
    cli.add_argument("--work-dir", type=Path, required=True)
    cli.add_argument("--real-ollama", action="store_true")
    args = cli.parse_args()
    test_directory = args.work_dir.resolve(strict=True)
    work = test_directory / f"clean-portable-{uuid.uuid4().hex}"
    work.mkdir()
    try:
        root = validate_archive(args.archive, work)
        test_launch(root, args.real_ollama)
    finally:
        if work.resolve().parent == test_directory and not work.is_junction():
            shutil.rmtree(work)
