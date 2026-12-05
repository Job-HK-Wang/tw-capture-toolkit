# TW Capture Toolkit

**臺灣繁中截圖工具箱 · 基於 Snow Shot 的非官方衍生版**

**臺灣繁體中文** · [English](README.en.md) · [下載 Windows x64 可攜版](https://github.com/Job-HK-Wang/tw-capture-toolkit/releases/latest) · [圖文指南](docs/guide.zh-TW.md) · [問題回報](https://github.com/Job-HK-Wang/tw-capture-toolkit/issues) · [改版紀錄](CHANGELOG.md)

[![CI](https://github.com/Job-HK-Wang/tw-capture-toolkit/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/Job-HK-Wang/tw-capture-toolkit/actions/workflows/ci.yml)

TW Capture Toolkit 以 [mg-chao 維護的 Snow Shot](https://github.com/mg-chao/snow-shot) 為基礎，沿用上游的截圖、標註、固定畫面、捲動截圖與螢幕錄製等功能。原始專案、作者與授權聲明見[上游 README 原文](README.upstream.md)及[授權資訊](LICENSE.md)。本版基於上游[標籤 `v1.6.5_snow-shot`](https://github.com/mg-chao/snow-shot/tree/v1.6.5_snow-shot)，上游提交為 [`95b7074`](https://github.com/mg-chao/snow-shot/commit/95b70740db88692374b71573ea1c77b4c5dc0b0f)。[上游發行頁](https://github.com/mg-chao/snow-shot/releases)提供原版和其他平台的下載方式。

此改版新增或調整半透明桌面雪花選單、線條拉彎與自由折線、圖文蓋章、Windows 內建離線 OCR，以及 Google 網頁與本機 Ollama 兩種翻譯方式。版本為 `1.6.5-public.5`，發行 ZIP 與啟動程式沿用 `SnowShot-…` 檔名。

[![半透明雪花選單的桌面功能與繪圖工具](docs/images/guide/03-snowflake-menu.png)](docs/guide.zh-TW.md)

雪花選單示意圖來自 `public.4`。

## 快速上手

1. 從[最新版發行頁](https://github.com/Job-HK-Wang/tw-capture-toolkit/releases/latest)下載檔名以 `-windows-x64-portable.zip` 結尾的檔案，完整解壓縮至可寫入的資料夾。可用同一次發行的 `SHA256SUMS.txt` 驗證下載。
2. 開啟 `SnowShot-翻譯版.exe`。可攜包已含 .NET Runtime 與 ASP.NET Core 10.0.15。
3. 點桌面雪花，在「桌面功能」與「繪圖工具」兩個分頁切換。想變更快捷鍵、介面或翻譯設定，可從選單底部開啟「程式設定」。切換語系時，前往「一般」→「語言」。
4. 首次啟動會將設定寫入 `bin/portable/config.json`，預設臺灣繁體中文（`zh_TW`）與手動檢查更新。遠端 MCP 預設停用，翻譯服務用的兩把金鑰在本機產生。

### 介紹影片與圖文說明書

[![在 YouTube 觀看 TW Capture Toolkit 繁體中文介紹影片（public.4）](docs/images/guide/video-cover-zh-TW.png)](https://youtu.be/-RM0W2QL6fE)

[下載 MP4（public.4）](https://github.com/Job-HK-Wang/tw-capture-toolkit/releases/download/v1.6.5-public.4/TW-Capture-Toolkit-v1.6.5-public.4-intro-zh-TW.mp4) · [線上圖文說明書](docs/guide.zh-TW.md) · [下載 A4 PDF（public.4）](https://github.com/Job-HK-Wang/tw-capture-toolkit/releases/download/v1.6.5-public.4/TW-Capture-Toolkit-v1.6.5-public.4-guide-zh-TW.pdf)

### 浮動工具列與工作列捷徑

Windows 版首次啟動預設顯示半透明懸浮雪花圖示，單點即可開啟全功能選單。若要改用常駐浮動工具列，請對雪花按右鍵並選「圖示模式」。程式會記住偏好，下次啟動仍使用選定的模式。

要從 Windows 工作列一鍵啟動，先把可攜版放在固定資料夾。在 Windows PowerShell 執行下方指令以建立開始功能表捷徑，再搜尋 **TW Capture Toolkit**，按右鍵選「釘選到工作列」。捷徑會開啟支援翻譯的啟動器。移動可攜版後，請重新建立捷徑並釘選。

```powershell
& '.\portable-public\Create-StartMenuShortcut.ps1' -PortableDirectory 'C:\Apps\TW Capture Toolkit'
```

從目前原始碼建置的可攜包也附有 `Create-StartMenuShortcut.ps1`。在可攜包根目錄執行 `.\Create-StartMenuShortcut.ps1` 即可建立捷徑。 [Microsoft 工作列操作說明](https://support.microsoft.com/zh-tw/windows/experience/personalization/customize-the-taskbar-in-windows)

也可在檔案總管建立指向 `SnowShot-翻譯版.exe` 的捷徑，並把捷徑放入 `shell:Programs`。接著即可從 Windows 搜尋釘選。

## 功能與操作

| 想做的事 | 操作 |
| --- | --- |
| **截圖、標註、儲存** | 點雪花 →「截圖」→ 拖曳框選範圍。從標註工具列選箭頭、形狀或文字，完成後按磁片圖示儲存，或複製到剪貼簿。 |
| **編輯已存的圖片** | 在檔案總管選取要編輯的圖片，再從雪花的桌面功能選擇「編輯選取的影像」，使用共用標註工具列加上圖形、文字或印章。 |
| **長頁面與螢幕錄製** | 從雪花選「捲動截圖」擷取超出單一畫面的內容，或選「螢幕錄製」，框選區域後開始錄影，完成後停止並儲存。 |
| **把畫面留在桌面參考** | 截圖時使用「固定到螢幕」。也可從「截圖歷史」找到先前的截圖再固定。 |
| **複製圖片上的文字** | 從雪花選「文字辨識」並框選文字，或在截圖後點工具列的文字辨識圖示。可用語言取決於 Windows 已安裝的 OCR 語言。 |
| **翻譯畫面文字** | 從雪花選「文字翻譯」並框選內容。在「翻譯設定」的「翻譯服務」選「Google 翻譯（網頁）」或「Ollama（本機翻譯）」。請依下表選擇適合的文字流向。 |
| **蓋章與平鋪浮水印** | 從標註工具列開啟「蓋章」，輸入文字或匯入 PNG、JPG、WebP 圖片。選擇單枚後點一下放置，或切換平鋪，調整大小、透明度、角度及間距後按「套用」。 |

若要拼接或分割，在檔案總管選取影像後，點雪花選「拼接選取的影像」或「分割選取的影像」。桌面入口另有延遲截圖、截圖歷史、QR 碼與條碼辨識、LaTeX 公式辨識、表格辨識、Markdown 與 HTML 轉換和全螢幕畫布。進階辨識與轉換的可用性及資料處理方式依服務設定而異。繪圖工具的醒目提示、聚光燈、放大鏡、序號和濾鏡可用於標示重點、放大細節或處理畫面。

| 翻譯模式 | 文字傳送位置 |
| --- | --- |
| **Google 翻譯**（預設） | 選取的文字會透過預設瀏覽器送給 Google 翻譯網頁，無須 API 金鑰。長文先在本機開啟一次性分段頁，各段在點選連結後送到 Google。 |
| **Ollama 本機翻譯** | 只連到本機 `127.0.0.1:11434`，預設使用 `mistral:latest`。使用前須啟動 Ollama 並備妥本機模型。服務或模型無法使用時會顯示本機錯誤訊息，文字留在本機。 |

## 改版特色

- **半透明桌面入口**。雪花待機為 50% 不透明度，滑鼠移入時提高至 100%。單擊展開 18 個桌面動作、18 個繪圖工具與程式設定。再點雪花、點選單外或按 `Esc` 收合。拖曳後會記住位置，截圖期間會隱藏雪花與選單。
- **拉彎已有的箭頭或線條**。切到「箭頭」或「線條」工具，從線身任意位置拖曳，兩端保持原位。可在同一條曲線再拉出彎折或調整控制點。若要移動整條線，切到「選取元素」再拖曳。每次拉彎可用 `Ctrl+Z` 復原。
- **自由折線與折線箭頭**。選好對應樣式後按住左鍵畫第一段，放開後移到下一個位置再點一下。可反覆加入任意方向的線段。雙擊定稿，或按右鍵只保留已固定的線段。
- **圖片自動去背與常用印章**。已帶透明度的圖片會保留原樣。白底或單色背景可在本機去背，保留內孔和柔邊。背景難以判定時會保留原圖。可在預覽比較原圖與去背結果；常用印章與圖片副本保存在 `bin/portable/stamps/`。
- **內建離線辨識與手動更新**。一般文字辨識使用 Windows 的 `Windows.Media.Ocr`。智慧合併與智慧排版才需要下方的選配模型。可攜包附 PP-OCRv6 Small 相容資產和新合成的 CC0 快門音效。

### 選配的段落模型

如需智慧合併與排版，可自行準備合法取得且相符的模型，放到可攜版中的下列位置。可攜版會在本機核對檔案大小及 SHA-256。缺少模型或核對失敗時會保留原本的 OCR 辨識行，且不會自動下載模型。

`bin/assets/ocr/models/line2para-1-2-956253e/line2para_1_2-epoch12-signed-1.625.onnx`

## 與上游 1.6.5 的差異

| 項目 | 上游 `v1.6.5_snow-shot` | 本改版 |
| --- | --- | --- |
| 介面與更新 | 依上游設定及系統語系 | 預設臺灣繁體中文、手動檢查更新 |
| 桌面入口 | 既有浮動工具列 | 預設啟用半透明雪花圖示，單點開啟全功能選單，可切換為常駐浮動工具列 |
| 線條與箭頭 | 既有直線、曲線與直角折線樣式 | 線身任意處拉彎，可放開滑鼠續畫自由折線 |
| 蓋章與浮水印 | 既有文字浮水印 | 文字與圖片章、單枚與平鋪、本機自動去背及範本庫 |
| 翻譯 | 設定第三方翻譯服務 | 自含啟動器，預設 Google 翻譯網頁，可切換本機 Ollama |
| Windows OCR | 使用上游 OCR 執行元件及模型 | Windows.Media.Ocr 轉接器與可使用選配模型的本機段落分析器 |
| 發行內容 | 上游的既有建置及封裝 | 可攜包、對應原始碼、靜態相依來源及 SHA-256 清單 |

## 回報與貢獻

- 使用問題請在 [Issues](https://github.com/Job-HK-Wang/tw-capture-toolkit/issues) 附上可攜版版本、Windows 版本與重現步驟。
- 提交修正請見[貢獻指南](CONTRIBUTING.md)。安全漏洞請透過[資安政策](SECURITY.md)所列的私下回報入口提交。

## 建置與驗證

請使用 Visual Studio x64 Developer PowerShell，並備妥 CMake 4.2+、Ninja、Python 3.12+、MSVC、.NET 10、Qt 及 vcpkg。建置版號與套件名稱見[發行設定](portable-public/release-meta.json)。[發行檔案與授權](#發行檔案與授權)列有對應原始碼和 SHA-256 清單。可攜包驗收請使用[測試腳本](portable-public/Test-Public.py)。

<details>
<summary>完整建置與驗證</summary>

從原始碼根目錄使用 Visual Studio x64 Developer PowerShell。版本設定集中於 [release-meta.json](portable-public/release-meta.json)。

- 建置環境需要 CMake 4.2+、Ninja、Python 3.12+、MSVC x64、Windows SDK、.NET Framework 4.8 參考組件、.NET 10 SDK 和含 libclang 的 LLVM。此版可攜包使用 VS 2022 MSVC 14.44 建置。Rust 依[工具鏈設定](scripts/build-toolchain.json)，段落分析器另用 `nightly-2026-09-08-x86_64-pc-windows-msvc`。整合驗收需有 Pillow。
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

若 FFmpeg 或 OpenCV 的原始建置紀錄已不在本機，可將前一版已驗證的 `native-link-evidence.json` 傳入 `--baseline`。稽核會比對所有 vcpkg 連結輸入的檔名、套件與 SHA-256，全部相同時才沿用原建置設定證據。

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

</details>

## 發行檔案與授權

[`public.5` 發行頁](https://github.com/Job-HK-Wang/tw-capture-toolkit/releases/tag/v1.6.5-public.5)提供以下檔案，ZIP 檔名前綴為 `SnowShot-1.6.5-zh-TW-public.5`。

- `-windows-x64-portable.zip` 含可攜程式、封裝執行階段和 `share/snow-shot/licenses/LICENSES.txt`。
- `-source.zip` 含程式、啟動器、Windows OCR 轉接器、建置腳本與稽核工具的對應原始碼。
- `-native-dependency-sources.zip` 含 Qt 官方來源與修補、vcpkg 配方與上游封存、Rust crates 和標準函式庫來源，以及連結和 PE 匯入表核對紀錄。
- `SHA256SUMS.txt` 用於核對三個 ZIP 的完整性。

Snow Shot 應用程式與本改版整合程式採 GPL-3.0-or-later，各組件及 .NET 執行階段保留其授權。請參閱 [LICENSE.md](LICENSE.md)、[Snow Shot 著作權聲明](snow_shot/COPYRIGHT) 與[第三方授權聲明](snow_shot/THIRD_PARTY_NOTICES.md)。可攜包內含為本改版合成的快門音效。請參閱[音效授權](snow_shot/resources/audios/SHUTTER-LICENSE.txt)與[產生程式](snow_shot/resources/audios/generate_camera_shutter.py)。
