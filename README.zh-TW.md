# TW Capture Toolkit 建置與稽核筆記

> 下載、使用方式、改版特色與上游差異請見主文件 [README.md](README.md)；本改版的英文版見 [README.en.md](README.en.md)，上游英文原始說明見 [README.upstream.md](README.upstream.md)。

以 [mg-chao / Snow Shot](https://github.com/mg-chao/snow-shot) `v1.6.5_snow-shot` 為基礎，單一版本設定集中於 [portable-public/release-meta.json](portable-public/release-meta.json)。

## 啟動

從[最新版發行頁](https://github.com/Job-HK-Wang/tw-capture-toolkit/releases/latest)下載檔名以 `-windows-x64-portable.zip` 結尾的檔案。完整解壓縮後開啟 `SnowShot-翻譯版.exe`。首次啟動會於 `bin/portable` 建立臺灣繁中（`zh_TW`）、手動更新（`manual`）與 50% 不透明度桌面雪花選單設定，並產生本機翻譯服務專用隨機金鑰。

- **Google 翻譯（預設）**：無須 API 金鑰，透過預設瀏覽器開啟 Google 翻譯網頁送出所選文字（超長內容改由本機一次性 `/read/{id}` 分段開啟）。
- **Ollama 本機翻譯**：僅連線 `http://127.0.0.1:11434/`，預設模型 `mistral:latest`。Ollama 未就緒或模型不可用時，顯示繁體中文錯誤訊息，不會將文字轉送 Google。

## 建置與公開稽核快速參考

從 Visual Studio x64 Developer PowerShell 執行（所有 .NET / Rust / Python 中繼產物都會導向 `-BuildDirectory`，不寫入原始碼目錄）：

- `scripts/qt-toolchain.json` 記錄 Qt 6.12.0 來源雜湊；從官方封存解壓後使用 `portable-public/Apply-Qt-Source-Overlay.ps1` 套用修補，再以 `./scripts/build-static-qt.ps1 -Relocatable -DevelopmentModules` 建置無開發機路徑外洩的靜態 Qt。
- 若重新安裝 vcpkg 靜態套件，建置前設定 `$env:SNOW_VCPKG_STRIP_PATHS = '1'` 以搭配 `cmake/vcpkg-msvc-145-14.51-toolchain.cmake` 與 `cmake/vcpkg-overlay-ports` 中的路徑去敏與 OpenCV `version_string` 清理補丁。
- `-BasePortable` 僅需提供公開上游 QR（`bin/assets/qrcode/*`）與 PP-OCRv6 Small 相容模型（`ppocrv6-small-463ea9f`）資產目錄，`Pack.py` 會核對所有雜湊並為重建後的 `WindowsOcr.exe` 動態產生離線鎖定的 `asset-manifest.json` 與完成標記。

```powershell
# 正式建置與可攜包
./portable-public/Build-Public.ps1 `
    -BuildDirectory C:/work/p3-prod -QtPrefix C:/tools/qt-static-6.12.0 `
    -VcpkgRoot C:/tools/vcpkg -VcpkgInstalled C:/tools/vcpkg/installed/static `
    -LibClang C:/tools/llvm/bin -Dotnet C:/tools/dotnet10/dotnet.exe `
    -BasePortable C:/work/upstream-portable -ReleaseDirectory C:/work/out -LinkMap

# 測試目標建置
./portable-public/Build-Public.ps1 `
    -BuildDirectory C:/work/p3-tests -QtPrefix C:/tools/qt-static-6.12.0 `
    -VcpkgRoot C:/tools/vcpkg -VcpkgInstalled C:/tools/vcpkg/installed/static `
    -LibClang C:/tools/llvm/bin -NativeOnly -BuildTests

# 端到端驗收與相依稽核
$meta = Get-Content ./portable-public/release-meta.json -Raw | ConvertFrom-Json
$portable = Join-Path C:/work/out "$($meta.package_base)-windows-x64-portable.zip"
python -B ./portable-public/Test-Public.py $portable --work-dir C:/work/test --real-ollama
```

智慧段落功能需另備相符的選配本機模型。一般 Windows 離線 OCR 可直接使用。模型路徑與操作見[主文件](README.md)。

## 授權

原始組件、MicroTeX、`simd-paddle-ocr-rs`、Qt、vcpkg、Rust 及 .NET 授權見 [LICENSE.md](LICENSE.md) 與 [snow_shot/THIRD_PARTY_NOTICES.md](snow_shot/THIRD_PARTY_NOTICES.md)。本改版 `portable-public` 整合與建置程式採 `GPL-3.0-or-later`。公開發布時請連同同版本 `source.zip`、`native-dependency-sources.zip` 與 `SHA256SUMS.txt` 一併提供。
