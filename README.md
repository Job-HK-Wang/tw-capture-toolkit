# Snow Shot 1.6.5-public.4

**臺灣繁體中文** · [English](README.en.md) · [上游英文說明](README.upstream.md)

本專案是 [mg-chao / Snow Shot](https://github.com/mg-chao/snow-shot/tree/v1.6.5_snow-shot) 的非官方 Windows x64 可攜改版，基於上游標籤 `v1.6.5_snow-shot`。改版預設使用臺灣繁體中文，整合桌面雪花選單、線身拉彎與自由折線、圖文蓋章、Windows 內建離線 OCR，以及可切換 Google 網頁和本機 Ollama 的翻譯啟動器。

> [!IMPORTANT]
> 目前為待確認的公開候選版。可攜包使用新合成的快門音效，Windows 離線文字辨識可直接使用。智慧段落合併與排版需要自行提供相符的選配模型。

## 快速上手

1. 將 Windows x64 可攜 ZIP 完整解壓縮到可寫入的資料夾。
2. 開啟 `SnowShot-翻譯版.exe`。啟動器已封裝 .NET Runtime 與 ASP.NET Core 10.0.15，無須另外安裝這兩個執行階段。
3. 點桌面雪花展開選單。首次啟動於 `bin/portable/config.json` 建立臺灣繁體中文（`zh_TW`）、手動檢查更新和翻譯服務設定，停用遠端 MCP，並在本機產生兩把獨立的翻譯服務金鑰。

| 翻譯模式 | 文字傳送位置 |
| --- | --- |
| **Google 翻譯**（預設） | 選取的文字會透過預設瀏覽器送給 Google 翻譯網頁，無須 API 金鑰。長文先在本機開啟一次性分段頁，各段在點選連結後送到 Google。 |
| **Ollama 本機翻譯** | 只連到本機 `127.0.0.1:11434`，預設使用 `mistral:latest`。服務或模型無法使用時顯示本機錯誤訊息，文字留在本機。使用前須啟動 Ollama 並備妥本機模型。 |

## 功能與操作

- **桌面雪花選單**。待機 50% 不透明度，滑鼠移入時提高至 100%。單擊展開 18 個桌面動作、18 個繪圖工具和程式設定。再點雪花、點選單外或按 `Esc` 收合。拖曳可記住桌面位置，截圖期間會隱藏雪花與選單。
- **箭頭與線條拉彎**。切到「箭頭」或「線條」工具，從線身任意位置拖曳，兩端保持原位。可以在同一條曲線增加彎折或移動控制點。使用「選取元素」工具拖曳可整條移動，每次拉彎可按 `Ctrl+Z` 復原。
- **自由折線與自由折線箭頭**。切換樣式後，拖出第一段並放開左鍵。左鍵逐點續畫任意方向的直線。雙擊完成，或按右鍵以已固定的線段收尾。
- **蓋章與浮水印**。在截圖標註和圖片編輯器可輸入自訂文字或匯入 PNG、JPG、WebP 圖片，可選有無外框及外框顏色。單枚模式可預覽並連續蓋印。平鋪模式可調整大小、透明度、角度與間距，套用後可整層編輯、移除或復原。
- **本機自動去背與常用印章**。保留原圖透明度，對白底或單色背景支援去背、鏤空內孔和保留柔邊，背景判斷不可靠時保留原圖。可切回原圖比較。常用印章與圖片副本存於 `bin/portable/stamps/`。
- **Windows 本機 OCR**。文字辨識使用 `Windows.Media.Ocr`，可用語言依 Windows 已安裝的 OCR 語言而定。智慧合併與智慧排版使用選配的本機 `line2para` 模型。移除或缺少該模型時，基本 OCR 仍會回傳原辨識行。可攜包另含 PP-OCRv6 Small 相容資產。隨包 OCR 執行元件採離線清單，缺損時會顯示錯誤。

### 選配的段落模型

如需智慧合併與排版，可自行準備合法取得且相符的模型，放到可攜版中的下列位置。可攜版會在本機核對檔案大小及 SHA-256。缺少模型或核對失敗時會保留原本的 OCR 辨識行，且不會自動下載模型。

`bin/assets/ocr/models/line2para-1-2-956253e/line2para_1_2-epoch12-signed-1.625.onnx`

## 與上游 1.6.5 的差異

| 項目 | 上游 `v1.6.5_snow-shot` | 本改版 |
| --- | --- | --- |
| 介面與更新 | 依上游設定及系統語系 | 預設臺灣繁體中文、手動檢查更新 |
| 桌面入口 | 既有浮動工具列 | 預設啟用半透明雪花，單擊開啟全功能選單 |
| 線條與箭頭 | 既有直線、曲線與直角折線樣式 | 線身任意處拉彎，可放開滑鼠續畫自由折線 |
| 蓋章與浮水印 | 既有文字浮水印 | 文字與圖片章、單枚與平鋪、本機自動去背及範本庫 |
| 翻譯 | 設定第三方翻譯服務 | 自含啟動器，預設 Google 翻譯網頁，可切換本機 Ollama |
| Windows OCR | 使用上游 OCR 執行元件及模型 | Windows.Media.Ocr 轉接器與可使用選配模型的本機段落分析器 |
| 發行內容 | 上游的既有建置及封裝 | 可攜包、對應原始碼、靜態相依來源及 SHA-256 清單 |

## 建置與驗證

從原始碼根目錄使用 Visual Studio x64 Developer PowerShell。版本設定集中於 [release-meta.json](portable-public/release-meta.json)。

- 建置環境需要 CMake 4.2+、Ninja、Python 3.12+、MSVC x64、Windows SDK、.NET Framework 4.8 參考組件、.NET 10 SDK 和含 libclang 的 LLVM。可攜候選版使用 VS 2022 MSVC 14.44。Rust 依[工具鏈設定](scripts/build-toolchain.json)，段落分析器另用 `nightly-2026-09-08-x86_64-pc-windows-msvc`。整合驗收需有 Pillow。
- 使用 `x64-windows-static` vcpkg 與倉庫的 overlays。重建靜態相依套件時可設定 `$env:SNOW_VCPKG_STRIP_PATHS = '1'`。
- Qt 6.12.0 靜態版使用 vcpkg 的 JPEG 函式庫。解壓已核對的官方 Qt 封存後，透過 [Qt 修補腳本](portable-public/Apply-Qt-Source-Overlay.ps1) 指定 `-QtSourceDirectory` 和含修補檔的 `-DependencySourceDirectory`，再以[靜態 Qt 建置腳本](scripts/build-static-qt.ps1) 的 `-DevelopmentModules -Relocatable` 建置。確認 CMake 快取包含 `FEATURE_system_jpeg:BOOL=ON`。
- `-BasePortable` 用來讀取上游 Windows x64 可攜版的 QR 資產與 PP-OCRv6 Small 相容模型。檔案與雜湊見 [QR 模型清單](cmake/FetchSnowShotQrModels.cmake) 和 [OCR 資產清單](snow_shot/packaging/snow-shot-ocr-asset-manifest.json)。段落分析模型為選配，不是封裝輸入。

以下範例從原始碼根目錄執行。請依手邊的工具與輸入調整路徑。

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

`-BuildTests` 搭配 `-NativeOnly` 或 `-ConfigureOnly` 使用。建置正式可攜版時使用獨立的建置目錄。

利用[相依稽核腳本](portable-public/audit/)收集對應來源並建立其餘兩包。如自訂 Cargo 或 rustup 的資料位置，請調整相應路徑。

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

Rust 標準函式庫來源須對應穩定版及 nightly 的實際編譯器提交。使用已安裝的 `rust-src`，或以 `--stdlib-inventory` 提供兩份官方封存的核對清單。

從產出的可攜 ZIP 進行端到端驗收。

```powershell
$meta = Get-Content ./portable-public/release-meta.json -Raw | ConvertFrom-Json
$portable = Join-Path $releaseDir "$($meta.package_base)-windows-x64-portable.zip"
python -B ./portable-public/Test-Public.py $portable --work-dir (Join-Path $work 'e2e')
```

測試實際 Ollama 翻譯前，先啟動 Ollama 並備妥 `mistral:latest`。可對 `Test-Public.py` 加入 `--real-ollama`，或執行獨立的翻譯元件檢查。

```powershell
$checkArtifacts = Join-Path $work 'check-artifacts'
& $dotnetExe run --project portable-public/translation/tests/Translation.Check.csproj -c Release `
    -p:UseArtifactsOutput=true "-p:ArtifactsPath=$checkArtifacts" -- $meta.runtime_version
```

## 發行檔案與授權

GitHub Releases 規劃提供以下檔案，ZIP 檔名前綴為 `SnowShot-1.6.5-zh-TW-public.4`。

- `-windows-x64-portable.zip` 含可攜程式、封裝執行階段和 `share/snow-shot/licenses/LICENSES.txt`。
- `-source.zip` 含程式、啟動器、Windows OCR 轉接器、建置腳本與稽核工具的對應原始碼。
- `-native-dependency-sources.zip` 含 Qt 官方來源與修補、vcpkg 配方與上游封存、Rust crates 和標準函式庫來源，以及連結和 PE 匯入表核對紀錄。
- `SHA256SUMS.txt` 用於核對三個 ZIP 的完整性。

Snow Shot 應用程式與本改版整合程式採 GPL-3.0-or-later，各組件及 .NET 執行階段保留其授權。請參閱 [LICENSE.md](LICENSE.md)、[Snow Shot 著作權聲明](snow_shot/COPYRIGHT) 與[第三方授權聲明](snow_shot/THIRD_PARTY_NOTICES.md)。可攜包內含為本改版合成的快門音效。請參閱[音效授權](snow_shot/resources/audios/SHUTTER-LICENSE.txt)與[產生程式](snow_shot/resources/audios/generate_camera_shutter.py)。
