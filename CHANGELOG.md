# TW Capture Toolkit 改版紀錄

**臺灣繁體中文** · [English](CHANGELOG.en.md)

## [1.6.5-public.5] - 2026-12-01

### 新增

- 隨可攜包提供開始功能表捷徑腳本，方便將程式釘選到 Windows 工作列。
- 在儲存庫加入[臺灣繁體中文圖文指南](docs/guide.zh-TW.md)。

### 變更

- 首次啟動預設顯示半透明的懸浮雪花。點一下即可展開工具選單。
- 在雪花的右鍵選單選「關閉」會暫時收起雪花。再次開啟 EXE 後，雪花會回到原本的位置。在程式設定中停用浮動工具列的選擇會保留。
- 可攜版啟動器與主程式的 EXE 都改用藍色六角雪花圖示。
- 更新繁中與英文 README，提供圖文指南與 [YouTube 介紹影片](https://youtu.be/-RM0W2QL6fE)的入口。

### 使用提示

- 若舊版曾透過右鍵選單關閉雪花，可在程式設定的「浮動工具列設定」重新啟用。若檔案總管仍顯示舊圖示，可先重新整理或重新開啟檔案總管。

## [1.6.5-public.4] - 2026-12-01

### 新增

- 發行預設為臺灣繁體中文的 Windows x64 可攜版，提供可攜包、對應原始碼、原生相依來源與 `SHA256SUMS.txt`。
- 隨可攜版提供桌面雪花選單、線條拉彎、自由折線及圖文蓋章。
- 整合 Windows 內建離線 OCR。智慧段落排版可使用自行提供的選配本機模型。
- 可在 Google 翻譯網頁與本機 Ollama 之間切換。

[1.6.5-public.5]: https://github.com/Job-HK-Wang/tw-capture-toolkit/releases/tag/v1.6.5-public.5
[1.6.5-public.4]: https://github.com/Job-HK-Wang/tw-capture-toolkit/releases/tag/v1.6.5-public.4
