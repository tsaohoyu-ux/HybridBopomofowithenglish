# HybridBopomofo（混打注音）

跨平台的繁體中文（大千注音）與英文混打輸入法，共用同一套 C++17 核心引擎（`EngineCore.cpp`）。macOS 版採 InputMethodKit 實作，Windows 版採低階鍵盤 Hook 實作，可在不頻繁切換系統輸入法的情況下進行中英混打，並保留單按 `Shift` 切換純英文模式的補救機制。

## 功能特色

- **中英混打免切換**：自動判斷注音序列、英文單字與混雜字串，減少手動切換輸入法的次數。
- **單按 `Shift` 切換純英文模式**：雙平台皆支援單按左或右 `Shift` 在「混打模式」與「純英文模式」間切換；搭配其他按鍵的組合鍵（如 `Shift + 字母`、`Shift + 符號`）不會觸發切換。
- **聲調修改限制**：已定案的中文字僅允許透過 `3`、`4`、`6`、`7` 四個聲調鍵修改聲調；按 `空白鍵`（平聲）不會覆寫已定案中文字，僅插入半形空白。
- **純數字與單碼一聲注音判斷**：
  - 單碼一聲注音（如 `0 + 空白` → `安`、`8 + 空白` → `阿`、`9 + 空白` → `挨`）與合法 2 碼純數字注音（如 `53` → `只`）會自動轉為中文。
  - 連續純數字（如 `100 `、`2026 `、`5678 `）維持數字輸出，避免誤觸聲調鍵而截斷成中文。
- **英數混雜與符號保留**：
  - 混雜英數字串（如 `bt5.4, no problem`、`macbook2026`、`onnx_model_v2.4.1`）維持英文與數字原樣。
  - 內部游標標記採用不可見控制字元 `\x1e`，輸入垂直線 `|` 可正常輸出。
- **注音打錯原地修補**：未定案的注音節點中，若誤按重複聲母或大千符號鍵（`;`、`,`、`.`、`/`、`-`），且槽位重組後存在於中文字典且不在英文字典內（例如 `ru.gr4` → `就`），將優先轉為中文。

## 專案結構

```text
├── EngineCore.cpp             # 共用 C++17 核心引擎
├── EngineCore.h
├── mac_ime_main.mm            # macOS InputMethodKit 前端
├── main_cli.cpp               # CLI 測試入口
├── CMakeLists.txt
├── install_macos.sh           # macOS 安裝腳本
├── build_dict.py              # 詞庫建置腳本
├── build_dict_weighted.py     # 加權詞庫建置腳本
├── zh_dict.txt                # 中文字典
├── en_dict.txt                # 英文字典
├── phrase_dict.txt            # 詞庫
├── phrase_dict_weighted.txt   # 加權詞庫
├── raw_bopomofo.yaml          # 原始注音資料
└── windows/
    ├── EngineCore_win.cpp     # 與核心同步的 Windows 版引擎
    ├── EngineCore_win.h
    ├── EngineCore.h
    ├── win_ime_main.cpp       # Windows 低階鍵盤 Hook 主程式
    ├── build_win.bat          # Windows 本機編譯腳本
    └── phrase_dict_weighted.txt
```

---

## macOS 安裝與使用

### 1. 安裝流程
1. 前往 **Releases** 下載並解壓縮 `HybridBopomofo_MacApp.zip`，取得 `HybridBopomofo.app`。
2. 將 `HybridBopomofo.app` 複製至系統輸入法目錄 `/Library/Input Methods/`（亦可透過終端機執行，需管理員密碼）：
   ```bash
   sudo rm -rf "/Library/Input Methods/HybridBopomofo.app" && sudo cp -R HybridBopomofo.app "/Library/Input Methods/"
   ```
3. 若因 ad-hoc 本機簽署遭系統阻擋，請在終端機執行：
   ```bash
   sudo xattr -rd com.apple.quarantine "/Library/Input Methods/HybridBopomofo.app"
   sudo codesign --force --deep --sign - "/Library/Input Methods/HybridBopomofo.app"
   ```
4. 前往 **系統設定 > 鍵盤 > 文字輸入 > 輸入方式 > 編輯...**，點擊左下角 **「＋」**，於「繁體中文」清單中新增 **HybridBopomofo**。
   - 若未立即顯示，請重新登出再登入，或重新開機後再新增。
   - 建議系統英文輸入來源與實體鍵盤佈局一致（例如美規 ANSI / U.S.），避免純英文放行模式下符號鍵位錯位。

### 2. 操作說明
- **單按左或右 `Shift`**：切換「混打模式」與「純英文模式」。
- 混打模式下按 `Shift` 組合常用符號（`?`、`:`、`_`、`+`、`<`、`>`）已固定對應美規 ANSI 鍵位。
- 輸入版本號或可能與聲調鍵衝突的英數短字串（如 `py3.1`、`v2.4.1`）時，建議先單按 `Shift` 切換至純英文模式輸入。

### 3. 解除安裝流程
1. 先切換至其他輸入法，前往 **系統設定 > 鍵盤 > 文字輸入 > 輸入方式 > 編輯...**，選取 **HybridBopomofo** 並點擊 **「－」** 移除。
2. 在終端機結束背景程序並刪除 `.app`：
   ```bash
   killall -9 HybridBopomofo 2>/dev/null || true
   sudo rm -rf "/Library/Input Methods/HybridBopomofo.app"
   ```
3. 重新登出再登入 macOS（或重新開機），確保輸入法選單不再殘留項目。

---

## Windows 安裝與使用

Windows 版採用低階鍵盤 Hook 運作，不寫入登錄檔亦無須安裝系統級 IME 驅動。

### 1. 前置需求
- Windows 10 / Windows 11
- 已安裝下列任一 C++17 編譯器並加入系統 `PATH` 環境變數：
  - MinGW-w64（`g++`）
  - Visual Studio C++ Build Tools（`cl`）

### 2. 安裝與啟動
1. 前往 **Releases** 下載 `HybridBopomofo_WinPackage.zip`，解壓縮至固定資料夾（例如 `C:\Tools\HybridBopomofo`）。
2. 進入 `windows` 資料夾，確認內含 `EngineCore_win.cpp`、`EngineCore_win.h`、`EngineCore.h`、`win_ime_main.cpp`、`build_win.bat`、`phrase_dict_weighted.txt` 共 6 個檔案。
3. 雙擊執行 `build_win.bat`，腳本會自動偵測 `g++` 或 `cl` 並編譯出 `HybridBopomofoWin.exe`。
4. 雙擊執行 `HybridBopomofoWin.exe` 即可開始使用。
   - 若需開機自動啟動，可建立 `HybridBopomofoWin.exe` 捷徑，按 `Win + R` 輸入 `shell:startup`，將捷徑放入開啟的啟動資料夾中。

### 3. 操作說明
- **單按左或右 `Shift`**：切換「混打模式」與「純英文模式」（純英文模式下所有按鍵直接放行給系統）。
- **`Ctrl + Alt + H`**：開啟或關閉整個 `HybridBopomofoWin.exe` 的鍵盤攔截功能。

### 4. 解除安裝流程
1. 開啟工作管理員（`Ctrl + Shift + Esc`），找到 `HybridBopomofoWin.exe`，按右鍵選擇「結束工作」。
2. 若有設定開機啟動，按 `Win + R` 輸入 `shell:startup`，刪除裡面的捷徑。
3. 直接刪除解壓縮的程式資料夾即可。

---

## 快速驗證測資

安裝完成後，可於純文字編輯區依序輸入以下字串確認功能正常：

| 輸入按鍵序列 | 預期輸出 | 驗證項目 |
| :--- | :--- | :--- |
| `0 5j; ` | `安裝` | 單碼一聲注音與詞庫轉換 |
| `53` | `只` | 雙碼純數字注音 |
| `5678 ` | `5678 ` | 連續純數字不誤觸聲調鍵 |
| `ru.gr4` | `就` | 注音槽位原地覆寫修補 |
| `bt5.4, no problem ` | `bt5.4, no problem ` | 英數混雜字串保留 |
| `a\|b ` | `a\|b ` | 垂直線符號保留 |
| `su3 ` | `你 ` | 已定案字按空白鍵不改為平聲 |
