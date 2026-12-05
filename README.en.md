# TW Capture Toolkit

**Unofficial Snow Shot derivative for Windows x64**

[臺灣繁體中文](README.md) · **English** · [Download the Windows x64 portable build](https://github.com/Job-HK-Wang/tw-capture-toolkit/releases/latest) · [Illustrated guide (Traditional Chinese)](docs/guide.zh-TW.md) · [Report an issue](https://github.com/Job-HK-Wang/tw-capture-toolkit/issues) · [Changelog](CHANGELOG.en.md)

Based on [Snow Shot `v1.6.5_snow-shot` by mg-chao](https://github.com/mg-chao/snow-shot/tree/v1.6.5_snow-shot). The upstream commit is [95b7074](https://github.com/mg-chao/snow-shot/commit/95b70740db88692374b71573ea1c77b4c5dc0b0f). This repository publishes its own portable builds. See the [original upstream README](README.upstream.md) and the [upstream releases](https://github.com/mg-chao/snow-shot/releases) for other platforms and installation methods.

Capture and annotate screenshots, edit existing images, record the screen, and extract text on Windows. This derivative adds Traditional Chinese for Taiwan by default, flexible lines and arrows, reusable stamps and watermarks, and a choice of Google Translate in your browser or local Ollama.

[![Desktop actions and drawing tools in the translucent snowflake menu](docs/images/guide/03-snowflake-menu.png)](docs/guide.zh-TW.md)

Snowflake menu screenshot from `public.4`.

## Quick start

1. From the [latest release](https://github.com/Job-HK-Wang/tw-capture-toolkit/releases/latest), choose the file whose name ends in `-windows-x64-portable.zip`. Use `SHA256SUMS.txt` from the same release to verify the download.
2. Extract the entire ZIP into a writable folder, then open `SnowShot-翻譯版.exe`. The launcher bundles the .NET and ASP.NET Core runtimes.
3. Click the floating snowflake. Select a task in **Desktop actions**, start a capture with a tool in **Drawing tools**, or open **Settings** at the bottom.

The first launch uses Traditional Chinese. To switch to English, open **程式設定 → 一般 → 語言** from the snowflake menu and select **English**.

### Video and illustrated guide

[![Watch the TW Capture Toolkit introduction in Taiwan Mandarin on YouTube (public.4)](docs/images/guide/video-cover-zh-TW.png)](https://youtu.be/-RM0W2QL6fE)

[Download the MP4 (public.4)](https://github.com/Job-HK-Wang/tw-capture-toolkit/releases/download/v1.6.5-public.4/TW-Capture-Toolkit-v1.6.5-public.4-intro-zh-TW.mp4) · [Read the illustrated guide (Traditional Chinese)](docs/guide.zh-TW.md) · [Download the A4 PDF (Traditional Chinese, public.4)](https://github.com/Job-HK-Wang/tw-capture-toolkit/releases/download/v1.6.5-public.4/TW-Capture-Toolkit-v1.6.5-public.4-guide-zh-TW.pdf)

### Floating toolbar and Windows taskbar shortcut

On Windows, the app starts with a semi-transparent floating snowflake. Click once to open the full menu. To switch to the persistent floating toolbar, right-click the snowflake and select **Icon mode**. The app remembers your choice for subsequent launches.

For one-click launch, place the extracted portable build in a permanent folder. Run the command below in Windows PowerShell to create a Start menu shortcut, then search for **TW Capture Toolkit**, right-click it, and select **Pin to taskbar**. The shortcut opens the launcher with translation support. If you move the portable folder, recreate and pin the shortcut again.

```powershell
& '.\portable-public\Create-StartMenuShortcut.ps1' -PortableDirectory 'C:\Apps\TW Capture Toolkit'
```

Portable packages built from the current source also include `Create-StartMenuShortcut.ps1`. Run `.\Create-StartMenuShortcut.ps1` from the extracted folder to create the shortcut. [Microsoft's taskbar instructions](https://support.microsoft.com/en-us/windows/experience/personalization/customize-the-taskbar-in-windows)

You can also create a shortcut to `SnowShot-翻譯版.exe` in File Explorer and place it in `shell:Programs`. Use Windows Search to pin the shortcut.

### Common tasks

| To | Do this |
| --- | --- |
| Capture and annotate | Choose **Screenshot**, drag over a region, then add a shape, arrow, text, or highlight from the toolbar. Choose **Copy to clipboard** or **Save as file** to use the result. |
| Capture a long page | Choose **Scrolling screenshot**, select a scrollable region, and scroll through the content. Review the stitched preview before copying or saving. |
| Pin a reference | Choose **Pin to screen** and select a region to keep the capture above other windows. |
| Extract text from an image on screen | Choose **Text recognition**, select the region with text, then copy from the recognition result. Available languages depend on the Windows OCR language support installed on your device. |
| Translate text on screen | Choose **Text translation** and select the region with text. Use **Translation settings** to choose the **Translation service** and target language. The default Google service opens your browser and sends the selected text to Google. |
| Record the screen | Choose **Screen recording**, select the area, then use **Start recording** and **Stop recording**. |
| Edit, stitch, or split existing images | Select files in File Explorer first, then choose **Edit selected images**, **Stitch selected images**, or **Split selected images** from the snowflake menu. |

Other actions include delayed capture, screenshot history, QR and barcode recognition, LaTeX formula recognition, table recognition, Markdown and HTML conversion, and a full-screen canvas. Availability and data handling for advanced recognition or conversion depend on the services you configure.

## Features of this build

### Floating launcher and portable settings

The Full edition includes **18 desktop actions** and **18 drawing tools**. The snowflake uses 50% opacity until you hover, remembers where you drag it, and temporarily hides during capture. Click again, click outside, or press `Esc` to close its menu.

On first launch the app creates `bin/portable/config.json`, defaults to Traditional Chinese (Taiwan) and manual update checks, and leaves remote MCP disabled. The translation launcher generates separate local credentials for its two loopback endpoints.

### Bend lines and draw free polylines

- With **Line** or **Arrow** active, drag anywhere on an existing segment to bend it while keeping its endpoints fixed. Drag another part of the line to add a bend or move a control point. Use **Select elements** to move the whole object, or `Ctrl+Z` to undo a bend.
- Choose **Free polyline** or **Free polyline arrow**, drag the first segment, and release the mouse. Click to add points in any direction. Double-click to finish, or right-click to finish at the last placed point.

### Stamp images and add tiled watermarks

Open the **Stamp** tool while annotating a capture or editing an image. Choose **Text** to set the content, font, and color, or **Image** to import a local PNG, JPEG, or WebP. Both styles support an optional border.

- With **Single stamp**, preview the stamp under the pointer and click to place it. Use **Select elements** to move, resize proportionally, rotate, or delete it.
- With **Tiled watermark**, set size, opacity, angle, and spacing, then click **Apply** to fill the capture region or the entire image in the editor. Use **Edit applied watermark** or **Remove** to adjust or remove the layer.
- For image stamps, **Auto remove background** processes white or solid-color backgrounds locally while preserving existing transparency, holes, and semitransparent edges. When the background is ambiguous, the app keeps the original image and shows a notice.
- Use **Save as a new stamp** to reuse text or image settings later. Presets and copies of their images are stored in `bin/portable/stamps/`.

### Windows OCR and optional paragraph grouping

The rebuilt Windows OCR adapter (`WindowsOcr.exe`) recognizes text locally through `Windows.Media.Ocr` using the installed Windows OCR languages. The separate `snow-paragraph-layout.exe` helper uses an optional `line2para` model to group the results into paragraphs. The package also includes the PP-OCRv6 Small compatibility assets.

To enable paragraph grouping, place a lawfully obtained, matching model at the path below in the extracted portable folder. The application checks the local file size and SHA-256. If the model is missing or fails verification, the original OCR lines remain available. Model installation is manual.

`bin/assets/ocr/models/line2para-1-2-956253e/line2para_1_2-epoch12-signed-1.625.onnx`

### Translation and where your text goes

| Service | Data flow and prerequisites |
| --- | --- |
| **Google Translate (browser)** (`Google 翻譯（網頁）`, default) | The launcher opens Google Translate in your default browser with the text to translate. No Google API key is required. Longer selections open a single-use local page whose segment links send text to Google when opened. |
| **Ollama (local)** (`Ollama（本機翻譯）`) | Start Ollama with a local model, then select this service in **Translation settings** before translating. The launcher sends text only to `http://127.0.0.1:11434/` and defaults to `mistral:latest`. If Ollama is unavailable or translation fails, the app shows a local error and keeps the text on your device. |

## Differences from upstream 1.6.5

| Area | Upstream Snow Shot 1.6.5 | TW Capture Toolkit |
| --- | --- | --- |
| Language and updates | Upstream settings and system language | Traditional Chinese (Taiwan), manual update checks, and a separate portable data directory |
| Desktop launcher | Optional floating toolbar | Enabled by default as a half-transparent snowflake. One click opens the full menu, and the persistent floating toolbar is also available. |
| Lines and arrows | Straight-line drawing and existing control-point editing | Drag anywhere on a line or arrow to bend it and continue free polyline segments after releasing the mouse |
| Stamps and watermarks | Text watermark | Text and image stamps, local image background removal, tiled watermark layers, and portable presets |
| Translation | User-configured third-party translation APIs | Self-contained .NET launcher with Google Translate in the browser and local Ollama |
| Windows OCR | Prebuilt `snow-ocr-process` runtime | Rebuilt Windows OCR adapter and optional local paragraph grouping |
| Release verification | Upstream release workflow | Corresponding source, bundled notices, static-linking and PE import evidence, and SHA-256 for the three release ZIPs |

## Reporting and contributing

- For a usage issue, open an [issue](https://github.com/Job-HK-Wang/tw-capture-toolkit/issues) with your Windows version, portable build version, and steps to reproduce it.
- See the [contribution guide](CONTRIBUTING.md) before submitting fixes. Follow the private reporting instructions in the [security policy](SECURITY.md) for potential vulnerabilities.

## Build and verification

Use an x64 Visual Studio Developer PowerShell with CMake 4.2+, Ninja, Python 3.12+, MSVC, .NET 10, Qt, and vcpkg. See the [release metadata](portable-public/release-meta.json) for version and package naming, [release files and licenses](#release-files-and-licenses) for corresponding sources and checksums, and the [test script](portable-public/Test-Public.py) for portable package verification.

<details>
<summary>Full build and verification instructions</summary>

### Prerequisites and public inputs

Use an x64 Visual Studio Developer PowerShell and have the following tools and inputs available.

- An x64 MSVC toolchain, a Windows 10 or 11 SDK, and .NET Framework 4.8 reference assemblies. This portable release was built with Visual Studio 2022 MSVC 14.44.
- Python 3.12 or later, plus Pillow for the verification script. CMake 4.2 or later and Ninja.
- Stable Rust as specified in [scripts/build-toolchain.json](scripts/build-toolchain.json) and `nightly-2026-09-08-x86_64-pc-windows-msvc` for the paragraph layout component.
- LLVM with `libclang.dll` and a .NET 10 SDK that can publish the .NET and ASP.NET Core runtime version in [portable-public/release-meta.json](portable-public/release-meta.json).
- Static vcpkg packages for `x64-windows-static` with the overlays under `cmake/vcpkg-overlay-ports/` and `cmake/vcpkg-overlay-triplets/`. To strip build-machine paths from applicable vcpkg outputs during a rebuild, set `$env:SNOW_VCPKG_STRIP_PATHS = '1'` before building the dependencies.
- Static Qt 6.12.0 built from the pinned `qt-everywhere-src-6.12.0.tar.xz` archive. The archive digest is recorded in [scripts/qt-toolchain.json](scripts/qt-toolchain.json). Use the corresponding dependency archive's `qt-source-worktree-diff.json` and `qt-modified-files/` with [Apply-Qt-Source-Overlay.ps1](portable-public/Apply-Qt-Source-Overlay.ps1). Use vcpkg's JPEG library and verify `FEATURE_system_jpeg:BOOL=ON` in the Qt CMake cache.

The `-BasePortable` argument accepts an extracted upstream Windows x64 portable package or another directory containing the same public QR and PP-OCRv6 Small compatibility assets. The expected checksums are recorded in [cmake/FetchSnowShotQrModels.cmake](cmake/FetchSnowShotQrModels.cmake) and [snow_shot/packaging/snow-shot-ocr-asset-manifest.json](snow_shot/packaging/snow-shot-ocr-asset-manifest.json).

- `bin/assets/qrcode/{detect.caffemodel,detect.prototxt,sr.caffemodel,sr.prototxt}`
- `bin/assets/ocr/models/ppocrv6-small-463ea9f/*`

The optional paragraph model is not a packaging input.

### Build Qt and the portable package

Run these examples from the repository root. Adjust the tools, input folders, and build directories to match your setup.

```powershell
$work = [IO.Path]::GetFullPath((Join-Path $PWD.ProviderPath '../snow-shot-work'))
$tools = Join-Path $work 'tools'
$inputs = Join-Path $work 'inputs'
$qtArchive = Join-Path $inputs 'qt-everywhere-src-6.12.0.tar.xz'
$qtSrc = Join-Path $work 'qt-everywhere-src-6.12.0'
$qtPrefix = Join-Path $tools 'qt-static'
$existingDependencies = Join-Path $inputs 'native-dependency-sources'
$vcpkgRoot = Join-Path $tools 'vcpkg'
$vcpkgInstalled = Join-Path $vcpkgRoot 'installed/static'
$vcpkgBuildtrees = Join-Path $vcpkgRoot 'buildtrees'
$llvmBin = Join-Path $tools 'llvm/bin'
$assets = Join-Path $inputs 'upstream-portable'
$releaseDir = Join-Path $work 'release'
$dependencyDir = Join-Path $work 'dependency-sources'
$prod = Join-Path $work 'prod'
$testBuild = Join-Path $work 'tests'
$dotnetExe = (Get-Command dotnet -CommandType Application).Source
$cmakeExe = (Get-Command cmake -CommandType Application).Source
$ninjaExe = (Get-Command ninja -CommandType Application).Source

# Extract $qtArchive into $work, then apply the matching overlay.
./portable-public/Apply-Qt-Source-Overlay.ps1 -QtSourceDirectory $qtSrc `
    -DependencySourceDirectory $existingDependencies
./scripts/build-static-qt.ps1 -InstallPrefix $qtPrefix -SourceDirectory $qtSrc `
    -BuildDirectory (Join-Path $work 'qt-build') `
    -DependencyPrefix (Join-Path $vcpkgInstalled 'x64-windows-static') `
    -DevelopmentModules -Relocatable -Parallelism 8

$buildArgs = @{
    QtPrefix = $qtPrefix
    VcpkgRoot = $vcpkgRoot
    VcpkgInstalled = $vcpkgInstalled
    LibClang = $llvmBin
    CMake = $cmakeExe
    Ninja = $ninjaExe
}
./portable-public/Build-Public.ps1 @buildArgs -BuildDirectory $prod `
    -Dotnet $dotnetExe -BasePortable $assets -ReleaseDirectory $releaseDir -LinkMap

# Build the targeted native test executables in a separate directory.
./portable-public/Build-Public.ps1 @buildArgs -BuildDirectory $testBuild -NativeOnly -BuildTests
$testFilter = '^(snow-shot-(floating-toolbar|toolbar-main-panel|generated-icon-pack|ocr-presentation|stamp-(toolbar|image-processor|template-repository))|snow-canvas-stamp)-tests$'
ctest --test-dir $testBuild -R $testFilter --output-on-failure
```

`-BuildTests` works with `-NativeOnly` or `-ConfigureOnly`. Package a production executable from its own build directory. [.NET and package versions](portable-public/release-meta.json)

### Collect corresponding sources and verify the package

In the same shell, set the Cargo registry cache and rustup toolchains directory for your installation, such as the `registry/cache` directory under `CARGO_HOME` and the root of `RUSTUP_HOME`.

```powershell
$cargoCache = Join-Path $env:USERPROFILE '.cargo/registry/cache'
$rustupDir = Join-Path $env:USERPROFILE '.rustup'

python -B portable-public/audit/audit_qt_sources.py --archive $qtArchive `
    --qt-source $qtSrc --out-dir $dependencyDir
Copy-Item -LiteralPath $qtArchive -Destination $dependencyDir
python -B portable-public/audit/collect_native_sources.py --source . --vcpkg $vcpkgRoot `
    --vcpkg-installed $vcpkgInstalled --out-dir $dependencyDir
python -B portable-public/audit/collect_rust_sources.py --source . --build-dir $prod `
    --cargo-cache $cargoCache --rustup-dir $rustupDir --out-dir $dependencyDir
python -B portable-public/audit/collect_link_evidence.py --source . --build-dir $prod `
    --vcpkg-root $vcpkgRoot --vcpkg-installed $vcpkgInstalled --vcpkg-buildtrees $vcpkgBuildtrees `
    --qt-prefix $qtPrefix --dep-dir $dependencyDir
python -B portable-public/audit/package_release.py --source . --dep-dir $dependencyDir `
    --release-dir $releaseDir
```

If the original FFmpeg or OpenCV build logs are unavailable, pass a reviewed `native-link-evidence.json` from an earlier release as `--baseline`. The audit reuses its configuration evidence only when the names, packages, and SHA-256 hashes of every vcpkg linker input match.

Collect standard library sources for the exact stable and nightly toolchains used. Use their installed `rust-src` components, or pass `--stdlib-inventory` with an inventory and the two official archives it references.

```powershell
$meta = Get-Content ./portable-public/release-meta.json -Raw | ConvertFrom-Json
$portable = Join-Path $releaseDir "$($meta.package_base)-windows-x64-portable.zip"
python -B ./portable-public/Test-Public.py $portable --work-dir (Join-Path $work 'e2e')
```

To exercise real Ollama translation, start the local service with `mistral:latest` installed. Add `--real-ollama` to the portable test, then run the dedicated translation checks.

```powershell
$checkArtifacts = Join-Path $work 'check-artifacts'
& $dotnetExe run --project portable-public/translation/tests/Translation.Check.csproj -c Release `
    -p:UseArtifactsOutput=true "-p:ArtifactsPath=$checkArtifacts" -- $meta.runtime_version
```

</details>

## Release files and licenses

The [v1.6.5-public.5 release](https://github.com/Job-HK-Wang/tw-capture-toolkit/releases/tag/v1.6.5-public.5) provides these files and `SHA256SUMS.txt`.

| File | Contents |
| --- | --- |
| `SnowShot-1.6.5-zh-TW-public.5-windows-x64-portable.zip` | Windows x64 binaries, the translation launcher with .NET 10.0.15, and `share/snow-shot/licenses/LICENSES.txt` |
| `SnowShot-1.6.5-zh-TW-public.5-source.zip` | Corresponding application, translation and Windows OCR source code, build scripts, and release audit scripts |
| `SnowShot-1.6.5-zh-TW-public.5-native-dependency-sources.zip` | Official Qt 6.12.0 source and overlay, pinned vcpkg recipes and upstream archives, Rust crates and standard library sources, and linker map and PE import evidence |

The Snow Shot application and portable integration scripts are licensed under `GPL-3.0-or-later`. Bundled components keep their own licenses. [Project license](LICENSE.md) · [Copyright](snow_shot/COPYRIGHT) · [Third-party notices](snow_shot/THIRD_PARTY_NOTICES.md)

The portable package includes the newly synthesized shutter sound. See the [sound license](snow_shot/resources/audios/SHUTTER-LICENSE.txt) and the [synthesis script](snow_shot/resources/audios/generate_camera_shutter.py).
