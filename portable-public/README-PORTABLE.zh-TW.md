# TW Capture Toolkit 1.6.5-public.5 臺灣繁中非官方改版

將 ZIP 完整解壓縮到有寫入權限的資料夾，再開啟 `SnowShot-翻譯版.exe`。首次啟動會在 `bin/portable` 建立設定，並在本機產生兩把翻譯服務專用金鑰。程式預設使用臺灣繁體中文（`zh_TW`）與手動更新。

- **桌面浮動工具列**。預設顯示半透明懸浮雪花圖示，點一下開啟全功能選單。對雪花按右鍵並選「圖示模式」，即可切換為常駐浮動工具列。
- **Windows 工作列捷徑**。在可攜版資料夾內用 Windows PowerShell 執行 `.\Create-StartMenuShortcut.ps1`，再從開始功能表搜尋 **TW Capture Toolkit**，按右鍵選「釘選到工作列」。
  也可在檔案總管建立指向 `SnowShot-翻譯版.exe` 的捷徑，放入 `shell:Programs` 後再從開始功能表釘選。
- **雪花全功能選單**：點螢幕邊緣半透明（50%）雪花可原地展開 **18 個桌面動作**、**18 個繪圖工具**與底部**程式設定**；再點雪花、點選外部或按 `Esc` 收合，進入截圖時自動隱藏。
- **線條與箭頭拉彎／自由折線**：選取線條或箭頭後可拖曳線身任一處拉彎成平滑曲線；於樣式面板切換自由折線可放開滑鼠後繼續增加節點。
- **蓋章、自動去背與浮水印**：支援自訂文字與 PNG／JPG／WebP 圖片蓋章（可調無外框／有外框）、本機自動去背白底或單色背景（含內孔與柔邊）、單枚連續蓋章與重複平鋪浮水印，範本儲存於 `bin/portable/stamps/`。
- **Windows 本機離線 OCR**。一般文字辨識直接使用 Windows 內建 OCR。智慧段落合併與排版需在本機提供相符的選配模型，缺少模型時會保留原 OCR 辨識行。可攜包使用新合成的快門音效。
- **Google 翻譯（預設）**：無須 API 金鑰，開啟預設瀏覽器連至 Google 翻譯網頁送出所選文字。
- **Ollama 本機翻譯**：僅連線本機 `127.0.0.1:11434`（預設模型 `mistral:latest`）。Ollama 無法使用時僅顯示繁體中文錯誤訊息，不會將文字轉送 Google。

如需智慧段落功能，請將合法取得的相符模型放到 `bin/assets/ocr/models/line2para-1-2-956253e/line2para_1_2-epoch12-signed-1.625.onnx`。程式會在本機核對檔案大小與 SHA-256，且不會自動下載模型。

上游為 mg-chao 的 Snow Shot `v1.6.5_snow-shot`（GPL-3.0-or-later）。授權與第三方聲明位於 `share/snow-shot/licenses/LICENSES.txt` 與 `share/dotnet/`。合成快門音效的 CC0 授權聲明位於 `share/snow-shot/licenses/SHUTTER-LICENSE.txt`。對應原始碼與原生相依來源請參照同版 `source.zip` 與 `native-dependency-sources.zip`。
