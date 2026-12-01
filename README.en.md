# Snow Shot 1.6.5-public.4 · Unofficial Windows x64 portable build

[繁體中文](README.md) · **English** · [Upstream README](README.upstream.md)

Snow Shot captures the desktop and lets you annotate screenshots or edit existing images. This unofficial build is based on [mg-chao’s Snow Shot `v1.6.5_snow-shot`](https://github.com/mg-chao/snow-shot/tree/v1.6.5_snow-shot). It defaults to Traditional Chinese (Taiwan) and adds a floating desktop launcher, improved drawing and stamping, offline Windows OCR, and two translation modes. The original upstream documentation is preserved in [README.upstream.md](README.upstream.md).

> [!IMPORTANT]
> The `1.6.5-public.4` artifacts are release candidates for local review. The portable build includes a newly synthesized shutter sound and offline Windows text recognition. Smart paragraph grouping requires a compatible model supplied by the user.

## Quick start

1. Extract the entire Windows x64 portable ZIP to a writable folder.
2. Open `SnowShot-翻譯版.exe`. On first launch, it creates `bin/portable/config.json` and sets Traditional Chinese (Taiwan), manual update checks, and the floating snowflake launcher as defaults. It disables remote MCP and generates separate 32-byte random bearer tokens for the two translation endpoints on a random loopback port.
3. Click the snowflake and choose **Screenshot** to capture and annotate. To edit existing images, select them in File Explorer and choose **Edit selected images** from the snowflake menu. Both toolbars provide lines, arrows, and stamps.
4. Choose the translation mode before translating sensitive text. The default Google Translate mode sends the selected text to Google through your browser. Choose **Ollama** for local-only translation with an installed local model.

The launcher includes .NET and ASP.NET Core 10.0.15 in `bin/translation/`. It can run without a separate .NET installation.

## Features

### Floating desktop launcher

The snowflake rests at 50% opacity and becomes fully opaque on hover. Drag it to reposition it. Snow Shot remembers where you leave it and opens the menu toward available screen space.

| Action | What happens |
| --- | --- |
| Click the snowflake | Opens the **Desktop actions** and **Drawing tools** tabs, with a **Settings** button at the bottom. |
| Click the snowflake again, click outside, or press `Esc` | Closes the menu and restores the floating button. |
| Choose an item | Closes the menu and runs a desktop action, starts a capture with the selected drawing tool, or opens Settings. |
| Start a capture | Temporarily hides the launcher and its menu, then restores the launcher after capture. |

The Full edition provides **18 desktop actions**. The ten visible by default are Screenshot, Run after a delay, Pin to screen, LaTeX formula recognition, Barcode recognition, Table recognition, Text translation, Screen recording, Scrolling screenshot, and Text recognition. The other eight are Save as file, Convert to Markdown, Convert to HTML, Screenshot history, Full-screen canvas, Stitch selected images, Split selected images, and Edit selected images.

The **18 drawing tools** are Select elements, Shape, Speech bubble, Arrow, Distance annotation, Angle annotation, Bracket annotation, Line, Brush, Highlight, Spotlight, Magnifier, Text, Sequence number, Filter, Eraser, Watermark, and Stamp. Free polylines and saved stamp presets are available in the relevant tool options.

### Curved lines and arrows, free polylines

- With the **Line** or **Arrow** tool active, drag an existing segment from any point to bend it into a smooth curve. The endpoints stay fixed. Drag elsewhere to add another bend or adjust an existing control point. With **Select elements** active, dragging the segment moves the whole object. Press `Ctrl+Z` to undo a bend.
- To draw a free polyline or a free polyline arrow, select the polyline style, drag the first segment, and release the mouse. Click to add vertices in any direction. Double-click to finish or right-click to finish at the last placed vertex.

### Stamps, local background removal, and tiled watermarks

- **Single stamps.** Preview a stamp under the pointer and click to place it. Each placement can be undone separately with `Ctrl+Z`. Use **Select elements** to move, resize proportionally, rotate, or delete a stamp.
- **Tiled watermarks.** Fill the selected capture region or the entire image in the editor. Set size, opacity, rotation, and spacing. After selecting **Apply**, you can still edit, remove, or undo the watermark as a layer.
- **Text and images.** Customize the text, font, and color, or import a local PNG, JPEG, or WebP. A border is optional for both.
- **Automatic background removal.** Runs locally, preserves existing transparency, and can remove white or solid-color backgrounds from opaque images. It preserves enclosed holes and semitransparent edges. You can switch to the original image. When the background cannot be identified reliably, the tool keeps the original and displays a notice.
- **Presets.** Save text, images, borders, and layout settings under a name. The portable build stores presets and copies of their images under `bin/portable/stamps/`, so the original image files can move independently. You can edit, rename, or delete the presets.

### Windows OCR and paragraph grouping

The rebuilt Windows OCR adapter (`WindowsOcr.exe`) recognizes text locally through `Windows.Media.Ocr`, using the OCR languages available on the Windows system. The separate `snow-paragraph-layout.exe` helper can group results into paragraphs locally with an optional `line2para` model. Without that model, Windows OCR still returns the original recognized lines. The package also includes the PP-OCRv6 Small compatibility assets.

The OCR runtime manifest uses an offline placeholder URL. If the runtime is missing or damaged, Snow Shot reports the problem and leaves it for local repair.

#### Optional paragraph model

To use smart paragraph grouping, place a lawfully obtained, matching model at the following path in the extracted portable folder. The application checks the local file size and SHA-256. If the model is unavailable or fails validation, the original OCR lines remain available. The portable build never downloads this model automatically.

`bin/assets/ocr/models/line2para-1-2-956253e/line2para_1_2-epoch12-signed-1.625.onnx`

### Translation and where your text goes

| Mode | Text destination |
| --- | --- |
| **Google Translate (default)** | The launcher opens Google Translate in your default browser and passes it the selected text. No Google API key is required. Longer selections open a single-use local page with links that send the text to Google in chunks. |
| **Ollama (local)** | The launcher connects only to `http://127.0.0.1:11434/`. The default is `mistral:latest`. Proxy use and redirects are disabled. Cloud model tags are rejected. If Ollama is unavailable or translation fails, the app returns a local Traditional Chinese error and keeps the text off Google. |

## Comparison with upstream 1.6.5

| Area | Upstream Snow Shot 1.6.5 | Unofficial Windows x64 portable build |
| --- | --- | --- |
| Language and updates | Upstream settings and system language | Traditional Chinese (Taiwan), manual update checks, and a separate portable data directory |
| Desktop launcher | Optional floating toolbar | Enabled by default as a half-transparent snowflake with 18 desktop actions, 18 drawing tools, and Settings |
| Lines and arrows | Straight-line drawing and existing control-point editing | Drag anywhere on a line or arrow to bend it. Add free polyline segments after releasing the mouse. |
| Stamps and watermarks | Text watermark | Text and image stamps, local image background removal, tiled watermark layers, and portable presets |
| Translation | User-configured third-party translation APIs | Self-contained .NET launcher with Google Translate in the browser and local Ollama |
| Windows OCR | Prebuilt `snow-ocr-process` runtime | Rebuilt Windows OCR adapter and optional local paragraph grouping, with OCR runtime downloads disabled |
| Release verification | Upstream release workflow | Build machine path stripping, fixture interface disabled in the production executable, and bundled license, linker map, and PE import evidence |

## Build and verification

### Prerequisites and public inputs

Use an x64 Visual Studio Developer PowerShell and have the following tools and inputs available.

- An x64 MSVC toolchain, a Windows 10 or 11 SDK, and .NET Framework 4.8 reference assemblies. This portable candidate was built with Visual Studio 2022 MSVC 14.44.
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

## Release files and licenses

A release of `1.6.5-public.4` would pair these files with `SHA256SUMS.txt`.

| File | Contents |
| --- | --- |
| `SnowShot-1.6.5-zh-TW-public.4-windows-x64-portable.zip` | Windows x64 binaries, the translation launcher with .NET 10.0.15, and `share/snow-shot/licenses/LICENSES.txt` |
| `SnowShot-1.6.5-zh-TW-public.4-source.zip` | Corresponding application, translation and Windows OCR source code, build scripts, and release audit scripts |
| `SnowShot-1.6.5-zh-TW-public.4-native-dependency-sources.zip` | Official Qt 6.12.0 source and overlay, pinned vcpkg recipes and upstream archives, Rust crates and standard library sources, and linker map and PE import evidence |

The Snow Shot application and portable integration scripts are licensed under `GPL-3.0-or-later`. Bundled components keep their own licenses. [Project license](LICENSE.md) · [Copyright](snow_shot/COPYRIGHT) · [Third-party notices](snow_shot/THIRD_PARTY_NOTICES.md)

The portable package includes the newly synthesized shutter sound. See the [sound license](snow_shot/resources/audios/SHUTTER-LICENSE.txt) and the [synthesis script](snow_shot/resources/audios/generate_camera_shutter.py).
